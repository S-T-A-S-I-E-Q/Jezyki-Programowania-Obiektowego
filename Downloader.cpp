/**
 * @file Downloader.cpp
 * @brief Implementacja pobierania i rozpakowywania paczki GTFS z serwera ZTM Poznań.
 *
 * Ten plik zawiera dwie funkcje statyczne klasy Downloader:
 *   - downloadGTFS() – pobiera plik ZIP z internetu przy użyciu WinAPI URLDownloadToFileW
 *   - extractZIP()   – rozpakowuje pobrany ZIP za pomocą PowerShell Expand-Archive
 *
 * Nie używa zewnętrznych bibliotek HTTP ani ZIP – wyłącznie Windows API i PowerShell.
 * Wymagane linkowanie: urlmon.lib (automatycznie przez #pragma comment)
 */

// --- Nagłówki projektu ---
#include "Downloader.h"   // deklaracja klasy Downloader ze statycznymi metodami
#include "AppException.h" // wyjątek DownloadException (błąd pobierania/rozpakowywania)

// --- Nagłówki Windows ---
#include <windows.h>  // ogólne API Windows (HRESULT, SUCCEEDED, etc.)
#include <urlmon.h>   // URLDownloadToFileW – pobieranie plików przez HTTP (WinInet)
#include <shlobj.h>   // funkcje Shell (nie używane bezpośrednio, ale wymagane przez urlmon)

// --- Nagłówki standardowe C++ ---
#include <iostream>   // std::cout – komunikaty diagnostyczne w konsoli
#include <fstream>    // std::ifstream – do sprawdzania czy plik istnieje (nie używane tu bezpośrednio)
#include <string>     // std::string, std::to_string

// Automatyczne linkowanie biblioteki urlmon (bez ręcznej konfiguracji CMake)
#pragma comment(lib, "urlmon.lib")

// =============================================================================
// downloadGTFS – pobiera plik GTFS (ZIP) z internetu
// =============================================================================

bool Downloader::downloadGTFS(const std::string& url, const std::string& outputPath) {
    std::cout << "Pobieranie: " << url << std::endl; // info do konsoli

    // URLDownloadToFileW przyjmuje ścieżki jako szerokie znaki (wchar_t) – konwersja std::string → std::wstring
    std::wstring wUrl(url.begin(),        url.end());        // URL w formacie wstring
    std::wstring wOutput(outputPath.begin(), outputPath.end()); // ścieżka docelowa w formacie wstring

    // Wywołaj Windows API do pobrania pliku przez HTTP/HTTPS
    // nullptr – bez obiektu notyfikacyjnego (synchroniczne pobieranie)
    // 0 – domyślne flagi
    // nullptr – bez cache'a
    HRESULT hr = URLDownloadToFileW(nullptr, wUrl.c_str(), wOutput.c_str(), 0, nullptr);

    if (SUCCEEDED(hr)) {
        // hr == S_OK (0) – plik pobrany pomyślnie
        std::cout << "Pobrano: " << outputPath << std::endl;
        return true;
    }

    // HRESULT != S_OK – coś poszło nie tak (brak internetu, błąd serwera, zły URL)
    // Rzucamy wyjątek zamiast cichego return false – łatwiej obsłużyć w main()
    throw DownloadException(
        "Nie mozna pobrac pliku GTFS.\n"
        "Sprawdz polaczenie z internetem.\n"
        "URL: " + url + "\n"
        "Kod bledu HRESULT: " + std::to_string(hr) // hr jako liczba (np. 0x800C0008 = brak internetu)
    );
}

// =============================================================================
// extractZIP – rozpakowuje archiwum ZIP do wskazanego katalogu
// =============================================================================

bool Downloader::extractZIP(const std::string& zipPath, const std::string& extractDir) {
    std::cout << "Rozpakowywanie: " << zipPath << std::endl; // info do konsoli

    // Konwersja ścieżek na wstring (wymagane przez niektóre Windows API)
    // W tym przypadku używamy system() więc wstring nie jest bezpośrednio potrzebny,
    // ale zostawiamy dla ewentualnej przyszłej rozbudowy z ShellExecuteW
    std::wstring wZip(zipPath.begin(),    zipPath.end());
    std::wstring wDir(extractDir.begin(), extractDir.end());

    // Zbuduj polecenie PowerShell do rozpakowywania
    // Expand-Archive: wbudowane polecenie PowerShell (dostępne od Windows 8.1+)
    // -Path           : ścieżka do pliku ZIP
    // -DestinationPath: katalog docelowy
    // -Force          : nadpisz istniejące pliki bez pytania
    std::string cmd = "powershell -Command \"Expand-Archive -Path '" + zipPath
                    + "' -DestinationPath '" + extractDir + "' -Force\"";

    // Uruchom polecenie i poczekaj na zakończenie
    // system() zwraca kod wyjścia procesu: 0 = sukces, != 0 = błąd
    int result = system(cmd.c_str());

    if (result == 0) {
        // PowerShell zakończył się kodem 0 = rozpakowywanie się powiodło
        std::cout << "Rozpakowano do: " << extractDir << std::endl;
        return true;
    }

    // Kod wyjścia != 0 – PowerShell zgłosił błąd (np. uszkodzony ZIP, brak miejsca)
    throw DownloadException(
        "Nie mozna rozpakowac archiwum ZIP.\n"
        "Plik: " + zipPath + "\n"
        "Katalog docelowy: " + extractDir
    );
}
