/**
 * @file OllamaClient.cpp
 * @brief Implementacja klienta REST API do komunikacji z lokalnym serwerem Ollama.
 *
 * Ten plik realizuje niskopoziomową komunikację sieciową:
 *   - tworzy surowe gniazdo TCP (Winsock2) bez użycia żadnej biblioteki HTTP,
 *   - buduje ręcznie żądanie HTTP POST do endpointu /api/generate Ollama,
 *   - odbiera streamingową odpowiedź JSON i scala ją w jeden ciąg tekstowy.
 *
 * Używane biblioteki systemowe:
 *   - winsock2.h / ws2tcpip.h – gniazda TCP (Windows Sockets API)
 *   - ws2_32.lib              – automatycznie linkowana przez #pragma comment
 */

// --- Nagłówki projektu ---
#include "OllamaClient.h" // deklaracja klasy OllamaClient
#include "AppException.h" // wyjątek NetworkException (błąd sieci)

// --- Nagłówki systemowe Windows (Winsock2) ---
#include <winsock2.h>  // SOCKET, WSAStartup, socket(), connect(), send(), recv()
#include <ws2tcpip.h>  // inet_pton() – konwersja adresu IP z tekstu na binarny

// --- Nagłówki standardowe C++ ---
#include <sstream>    // std::istringstream – parsowanie odpowiedzi HTTP linia po linii
#include <stdexcept>  // std::runtime_error (używane pośrednio przez AppException)
#include <string>     // std::string, std::to_string
#include <algorithm>  // std::find (używane pośrednio)

// Automatyczne linkowanie biblioteki Winsock2 (bez potrzeby ręcznej konfiguracji CMake)
#pragma comment(lib, "ws2_32.lib")

// =============================================================================
// Konstruktor OllamaClient
// =============================================================================

OllamaClient::OllamaClient(const std::string& host, int port)
    : host_(host), port_(port) // inicjalizacja składowych przez listę inicjalizatorów
{
    WSADATA wsaData;
    // Zainicjuj bibliotekę Winsock2 (wymagane przed jakimkolwiek użyciem gniazd na Windows)
    // MAKEWORD(2, 2) = żądamy wersji 2.2 Winsock
    WSAStartup(MAKEWORD(2, 2), &wsaData);
}

// =============================================================================
// sendRequest – wysyła surowe żądanie HTTP i odbiera odpowiedź
// =============================================================================

std::string OllamaClient::sendRequest(const std::string& body) {
    // Utwórz gniazdo TCP (AF_INET = IPv4, SOCK_STREAM = TCP, 0 = protokół domyślny)
    SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);

    // Jeśli nie można utworzyć gniazda (np. brak uprawnień lub zasobów systemowych)
    if (sock == INVALID_SOCKET) {
        throw NetworkException(
            "Nie mozna utworzyc gniazda TCP.\n"
            "Kod bledu WSA: " + std::to_string(WSAGetLastError()) // kod błędu Windows
        );
    }

    // Wypełnij strukturę adresu serwera Ollama
    sockaddr_in server;
    server.sin_family = AF_INET;                 // rodzina adresów: IPv4
    server.sin_port   = htons(port_);            // port w kolejności sieciowej (big-endian)
    // inet_pton: zamień "localhost" → "127.0.0.1" (pętla zwrotna) lub użyj podanego IP
    inet_pton(AF_INET, host_ == "localhost" ? "127.0.0.1" : host_.c_str(), &server.sin_addr);

    // Próba nawiązania połączenia TCP z serwerem Ollama
    if (connect(sock, (sockaddr*)&server, sizeof(server)) != 0) {
        closesocket(sock); // zamknij gniazdo przed rzuceniem wyjątku (unikamy wycieku zasobów)
        // Rzuć wyjątek – Ollama nie jest uruchomiona lub port jest zablokowany
        throw NetworkException(
            "Ollama nie odpowiada na " + host_ + ":" + std::to_string(port_) + ".\n"
            "Uruchom serwer poleceniem: ollama run qwen2.5:3b"
        );
    }

    // Zbuduj żądanie HTTP POST ręcznie (bez bibliotek HTTP)
    // Format: nagłówki HTTP 1.1 + pusty wiersz + ciało JSON
    std::string request =
        "POST /api/generate HTTP/1.1\r\n"           // metoda i endpoint
        "Host: " + host_ + ":" + std::to_string(port_) + "\r\n" // wymagany nagłówek Host
        "Content-Type: application/json\r\n"        // mówimy serwerowi, że ciało to JSON
        "Content-Length: " + std::to_string(body.size()) + "\r\n" // długość ciała w bajtach
        "Connection: close\r\n"                     // zamknij połączenie po odpowiedzi
        "\r\n" + body;                              // pusty wiersz = koniec nagłówków, potem JSON

    // Wyślij żądanie przez gniazdo TCP
    send(sock, request.c_str(), (int)request.size(), 0);

    // Odbieraj odpowiedź w pętli (przyrostowo, bufor 4096 bajtów)
    std::string response;
    char buf[4096];
    int received;
    while ((received = recv(sock, buf, sizeof(buf) - 1, 0)) > 0) {
        buf[received] = '\0'; // zakończ bufor znakiem null (żeby traktować jako C-string)
        response += buf;      // doklejaj kolejne fragmenty do pełnej odpowiedzi
    }
    closesocket(sock); // zamknij gniazdo – połączenie zakończone

    // -------------------------------------------------------------------------
    // Parsowanie streamingowej odpowiedzi Ollama
    //
    // Ollama wysyła wiele obiektów JSON rozdzielonych newline, np.:
    //   {"model":"qwen2.5:3b","response":"Linia","done":false}
    //   {"model":"qwen2.5:3b","response":" 12","done":false}
    //   {"model":"qwen2.5:3b","response":"","done":true}
    //
    // Wyodrębniamy tylko wartości pola "response" i sklejamy je w jeden tekst.
    // -------------------------------------------------------------------------

    std::string result;

    // Znajdź koniec nagłówków HTTP (pusty wiersz \r\n\r\n) i weź tylko ciało odpowiedzi
    size_t pos = response.find("\r\n\r\n");
    if (pos != std::string::npos) {
        std::string body_part = response.substr(pos + 4); // wszystko po nagłówkach HTTP

        // Przetwarzaj odpowiedź linia po linii (każda linia to jeden obiekt JSON od Ollama)
        std::istringstream stream(body_part);
        std::string line;
        while(std::getline(stream, line)) {
            // Szukaj klucza "response":"..." w tej linii JSON
            size_t r = line.find("\"response\":\"");
            if (r != std::string::npos) {
                size_t start = r + 12; // przesuń o długość klucza "response":"" (12 znaków)

                // Znajdź zamykający cudzysłów wartości (unikaj escaped \" wewnątrz wartości)
                size_t end = line.find("\"", start);
                while (end != std::string::npos && line[end-1] == '\\') {
                    end = line.find("\"", end + 1); // przesuń się za escaped cudzysłów
                }

                if (end != std::string::npos) {
                    std::string chunk = line.substr(start, end - start); // wytnij wartość "response"

                    // Odkoduj sekwencje ucieczki JSON: \n → newline
                    size_t p = 0;
                    while ((p = chunk.find("\\n", p)) != std::string::npos) {
                        chunk.replace(p, 2, "\n"); // zastąp dosłowne \n prawdziwym znakiem nowej linii
                    }

                    result += chunk; // doklejaj fragment odpowiedzi modelu
                }
            }
        }
    }

    // Jeśli nic nie wyodrębniono (np. błąd formatu) – zwróć komunikat zastępczy
    return result.empty() ? "Brak odpowiedzi z modelu." : result;
}

// =============================================================================
// askModel – wysyła prompt do modelu i zwraca jego odpowiedź
// =============================================================================

std::string OllamaClient::askModel(const std::string& model, const std::string& prompt) {
    // Przed wstawieniem promptu do JSON musimy escape'ować znaki specjalne,
    // bo JSON nie akceptuje surowych cudzysłowów ani newline wewnątrz stringa

    std::string escaped; // wersja promptu bezpieczna dla JSON
    for (char c : prompt) {
        if      (c == '"')  escaped += "\\\""; // " → \" (ucieczka cudzysłowu)
        else if (c == '\n') escaped += "\\n";  // newline → \n (sekwencja JSON)
        else if (c == '\r') escaped += "\\r";  // carriage return → \r
        else if (c == '\\') escaped += "\\\\"; // backslash → \\ (podwójny)
        else                escaped += c;       // pozostałe znaki bez zmian
    }

    // Zbuduj ciało żądania JSON: {"model":"...", "prompt":"...", "stream":true}
    // stream:true = Ollama wysyła odpowiedź strumieniowo (fragment po fragmencie)
    std::string body = "{\"model\":\"" + model + "\",\"prompt\":\"" + escaped + "\",\"stream\":true}";

    // Przekaż do sendRequest – ta metoda obsługuje całą komunikację TCP
    return sendRequest(body);
}
