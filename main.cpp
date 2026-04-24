/**
 * @file main.cpp
 * @brief Punkt wejścia aplikacji GoPoznań.
 *
 * Ten plik zawiera dwie funkcje:
 *   - setupData() – przygotowuje dane GTFS (pobieranie, rozpakowywanie, parsowanie)
 *   - main()      – inicjalizuje Qt i uruchamia główne okno aplikacji
 *
 * Obsługa błędów: błędy inicjalizacji wyświetlane są przez QMessageBox
 * (zamiast crashowania aplikacji) – okno zawsze się otwiera, nawet bez danych GTFS.
 */

// --- Nagłówki projektu ---
#include "mainwindow.h"   // klasa głównego okna Qt (GUI)
#include "GtfsParser.h"   // parser danych GTFS (rozkłady ZTM)
#include "OllamaClient.h" // klient REST API Ollama (LLM)
#include "Downloader.h"   // pobieranie i rozpakowywanie GTFS z internetu
#include "AppException.h" // hierarchia wyjątków (DownloadException, GtfsException, ...)

// --- Nagłówki Qt ---
#include <QApplication> // klasa głównej aplikacji Qt – niezbędna przed jakimkolwiek widgetem
#include <QMessageBox>  // okno dialogowe z komunikatem błędu dla użytkownika
#include <QDir>         // operacje na katalogach (tworzenie katalogu data/)

// --- Nagłówki standardowe ---
#include <iostream> // std::cout – komunikaty diagnostyczne w konsoli

// =============================================================================
// setupData – przygotowuje dane GTFS (pobieranie + parsowanie)
// =============================================================================

/**
 * @brief Tworzy katalogi, pobiera GTFS i wczytuje go do parsera.
 * @param parser Referencja do parsera – zostanie wypełniony danymi po wywołaniu.
 */
void setupData(GtfsParser& parser) {
    // Ścieżki do pliku ZIP i katalogu z rozpakowanymi danymi
    std::string zipPath     = "data/ZTMPoznanGTFS.zip"; // docelowa lokalizacja pobranego ZIP
    std::string extractPath = "data/gtfs";              // katalog z plikami .txt (stops.txt, itp.)

    // Utwórz katalogi jeśli nie istnieją (Qt automatycznie tworzy brakujące poziomy)
    QDir().mkpath("data");                                    // katalog data/
    QDir().mkpath(QString::fromStdString(extractPath));       // katalog data/gtfs/

    // Sprawdź czy plik ZIP istnieje – fopen zwraca nullptr jeśli plik nie ma
    FILE* file = fopen(zipPath.c_str(), "r");
    if (!file) {
        // Plik ZIP nie istnieje – pobierz go z serwera ZTM Poznań
        std::cout << "Pobieram dane GTFS z ZTM Poznan..." << std::endl;
        Downloader::downloadGTFS(
            "https://www.ztm.poznan.pl/pl/dla-deweloperow/getGTFSFile", // URL serwera ZTM
            zipPath                                                       // zapisz tutaj
        );
        // downloadGTFS rzuca DownloadException jeśli pobieranie się nie powiodło
    } else {
        // Plik ZIP już istnieje na dysku – nie pobieraj ponownie
        fclose(file); // zamknij uchwyt pliku (był otwarty tylko do sprawdzenia)
        std::cout << "Znaleziono lokalny plik GTFS." << std::endl;
    }

    // Sprawdź czy stops.txt już istnieje (czyli czy ZIP był już rozpakowywany)
    FILE* stops_file = fopen((extractPath + "/stops.txt").c_str(), "r");
    if (!stops_file) {
        // stops.txt nie istnieje – rozpakuj ZIP do katalogu data/gtfs/
        std::cout << "Rozpakowuję dane GTFS..." << std::endl;
        Downloader::extractZIP(zipPath, extractPath);
        // extractZIP rzuca DownloadException jeśli rozpakowywanie się nie powiodło
    } else {
        // stops.txt istnieje – dane już wypakowane, pomijamy rozpakowywanie
        fclose(stops_file); // zamknij uchwyt pliku
    }

    // Wczytaj wszystkie 4 pliki GTFS do pamięci przez GtfsParser
    // Kolejność ma znaczenie: routes i trips muszą być przed stop_times
    std::cout << "Ladowanie danych GTFS do pamieci..." << std::endl;
    parser.parseStops    (extractPath + "/stops.txt");      // przystanki
    parser.parseRoutes   (extractPath + "/routes.txt");     // linie (tramwaje, autobusy)
    parser.parseTrips    (extractPath + "/trips.txt");      // kursy (kurs ↔ linia)
    parser.parseStopTimes(extractPath + "/stop_times.txt"); // czasy odjazdów (kurs ↔ przystanek ↔ czas)
    std::cout << "Dane ZTM gotowe!" << std::endl;
}

// =============================================================================
// main – punkt wejścia programu
// =============================================================================

int main(int argc, char *argv[]) {
    // Utwórz obiekt aplikacji Qt – MUSI być stworzony jako pierwszy przed jakimkolwiek widgetem
    // argc/argv przekazywane są dla Qt (obsługa parametrów linii komend, np. -style)
    QApplication app(argc, argv);

    // Utwórz parser i klienta Ollama jako obiekty statyczne (czas życia = cała aplikacja)
    // static = alokowane w segmencie BSS, nie na stosie – bezpieczne dla dużych obiektów
    static GtfsParser   parser;                   // parser danych GTFS (początkowo pusty)
    static OllamaClient ollama("localhost", 11434); // klient Ollama na domyślnym porcie

    // Próba załadowania danych GTFS z obsługą błędów
    // Aplikacja NIE crashuje przy błędach – okno otwiera się zawsze
    try {
        setupData(parser); // pobierz i wczytaj dane GTFS
    }
    catch (const DownloadException& e) {
        // Błąd pobierania lub rozpakowywania (brak internetu, uszkodzony ZIP)
        QMessageBox::warning(
            nullptr,                 // brak okna nadrzędnego (app jeszcze nie ma głównego okna)
            "Brak danych GTFS",      // tytuł okna dialogowego
            QString("Nie udało się pobrać danych rozkładowych ZTM.\n\n")
            + e.what()               // opis błędu z wyjątku
            + "\n\nAplikacja uruchomi się bez danych – wyszukiwanie nie będzie działać."
        );
        // Nie przerywamy działania – kontynuujemy z pustym parserem
    }
    catch (const GtfsException& e) {
        // Błąd wczytywania pliku GTFS (plik uszkodzony lub brakujące kolumny)
        QMessageBox::warning(
            nullptr,
            "Błąd danych GTFS",
            QString("Nie udało się wczytać danych rozkładowych.\n\n")
            + e.what()
            + "\n\nAplikacja uruchomi się bez danych."
        );
    }
    catch (const std::exception& e) {
        // Nieoczekiwany błąd systemowy (np. wyjątek z Qt lub systemu operacyjnego)
        QMessageBox::critical(
            nullptr,
            "Nieoczekiwany błąd",
            QString("Błąd podczas inicjalizacji:\n") + e.what()
        );
    }

    // Utwórz i wyświetl główne okno aplikacji
    // Wstrzykujemy zależności (parser i ollama) przez konstruktor (Dependency Injection)
    MainWindow window(&parser, &ollama);
    window.show(); // pokaż okno na ekranie

    // Uruchom pętlę zdarzeń Qt – aplikacja działa dopóki użytkownik nie zamknie okna
    // app.exec() zwraca kod wyjścia (0 = normalne zamknięcie)
    return app.exec();
}
