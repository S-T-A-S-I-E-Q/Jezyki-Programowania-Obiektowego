/**
 * @file Worker.cpp
 * @brief Implementacja klasy Worker – operacje GTFS i LLM w wątku roboczym.
 *
 * Każda metoda publiczna (slot) wykonuje swoją pracę w wątku roboczym
 * (do którego Worker został przeniesiony przez moveToThread).
 * Po zakończeniu emituje sygnał odebrany przez MainWindow w wątku UI
 * (Qt automatycznie używa QueuedConnection dla połączeń między wątkami).
 */

// --- Nagłówki projektu ---
#include "Worker.h"       // deklaracja klasy Worker
#include "GtfsParser.h"   // findDirectRoute(), getNextDepartures()
#include "OllamaClient.h" // askModel()
#include "AppException.h" // NetworkException, GtfsException, AppException

// --- Nagłówki Qt ---
#include <QString> // QString::fromStdString, replace, itp.

// =============================================================================
// Konstruktor
// =============================================================================

Worker::Worker(GtfsParser* parser, OllamaClient* ollama, QObject* parent)
    : QObject(parent),  // wywołaj konstruktor QObject (system rodzic/dziecko Qt)
      parser_(parser),  // zapamiętaj wskaźnik do parsera GTFS
      ollama_(ollama)   // zapamiętaj wskaźnik do klienta Ollama
{}

// =============================================================================
// searchRoute – wyszukiwanie trasy (GTFS + Ollama) – wykonywane w wątku roboczym
// =============================================================================

void Worker::searchRoute(const QString& from, const QString& to) {
    try {
        // KROK 1: Przeszukaj dane GTFS lokalnie (operacja CPU-bound, może trwać ~1s)
        // findDirectRoute() tylko CZYTA mapy – bezpieczne bez mutex (patrz Worker.h)
        std::string cpp_result = parser_->findDirectRoute(
            from.toStdString(),  // QString → std::string (parser używa std::string)
            to.toStdString()
        );

        // KROK 2: Zbuduj prompt dla modelu LLM
        // Instrukcja jest bardzo restrykcyjna – model ma TYLKO przepisać wynik C++,
        // bez żadnych dodatków (eliminacja hallucynacji numerów linii)
        std::string prompt =
            "Twoim zadaniem jest WYŁĄCZNIE przepisanie tekstu udostępnionego przez system pod 'WynikC++'. "
            "NIE dodawaj od siebie żadnych innych numerów, żadnych słów 'WynikC++', 'Linia', 'Odpowiedź', "
            "po prostu goły przepisz zawartość.\n"
            "WynikC++: " + cpp_result; // wklej rzeczywisty wynik z parsera

        // KROK 3: Wyślij prompt do Ollamy i poczekaj na odpowiedź (operacja IO-bound, ~kilka sekund)
        // askModel() może rzucić NetworkException jeśli Ollama nie jest uruchomiona
        std::string llm_response = ollama_->askModel("qwen2.5:3b", prompt);

        // KROK 4: Sformatuj wynik jako HTML i wyemituj sygnał do MainWindow
        // Qt automatycznie dostarczy sygnał do wątku UI przez QueuedConnection
        QString html =
            "<b>Wynik dla trasy " + from + " → " + to + ":</b><br>"
            + QString::fromStdString(llm_response);

        emit routeReady(html); // odebrany przez MainWindow::onRouteReady() w wątku UI
    }
    catch (const NetworkException& e) {
        // Ollama nie odpowiada – emituj sygnał błędu z typem "network"
        emit errorOccurred(QString::fromUtf8(e.what()), "network");
    }
    catch (const GtfsException& e) {
        // Plik GTFS niedostępny lub uszkodzony – emituj sygnał błędu z typem "gtfs"
        emit errorOccurred(QString::fromUtf8(e.what()), "gtfs");
    }
    catch (const AppException& e) {
        // Inny błąd aplikacji z hierarchii AppException
        emit errorOccurred(QString::fromUtf8(e.what()), "app");
    }
    catch (const std::exception& e) {
        // Nieoczekiwany błąd systemowy spoza hierarchii aplikacji
        emit errorOccurred(QString::fromUtf8(e.what()), "unknown");
    }
}

// =============================================================================
// getDepartures – pobieranie odjazdów (tylko GTFS) – wykonywane w wątku roboczym
// =============================================================================

void Worker::getDepartures(const QString& from) {
    try {
        // Pobierz odjazdy z parsera GTFS (tylko odczyt danych, bezpieczne bez mutex)
        // getNextDepartures() zwraca tekst z sekcjami "Dostepne tramwaje:" i "Dostepne autobusy:"
        std::string departures = parser_->getNextDepartures(from.toStdString());

        // Zbuduj HTML – zamień zwykły tekst na kolorowe sekcje z emoji
        QString html = "<b style='font-size:14px; color:#4fc3f7;'>Najbliższe odjazdy z: "
                       + from + "</b><br><br>";

        html += QString::fromStdString(departures)
                    // Zamień "Dostepne tramwaje:" na pomarańczowy nagłówek z emoji tramwaju
                    .replace("Dostepne tramwaje:",
                             "<span style='color:#ffb74d; font-weight:bold; font-size:13px;'>🚋 Tramwaje:</span>")
                    // Zamień "Dostepne autobusy:" na zielony nagłówek z emoji autobusu
                    .replace("Dostepne autobusy:",
                             "<br><span style='color:#81c784; font-weight:bold; font-size:13px;'>🚌 Autobusy:</span>")
                    // Wyróżnij słowo "Brak" czerwonym kolorem
                    .replace("Brak", "<span style='color:#ef9a9a;'>Brak</span>")
                    // Zamień znaki nowej linii na HTML <br> (QTextEdit renderuje HTML)
                    .replace("\n", "<br>");

        emit departuresReady(html); // odebrany przez MainWindow::onDeparturesReady() w wątku UI
    }
    catch (const GtfsException& e) {
        emit errorOccurred(QString::fromUtf8(e.what()), "gtfs");
    }
    catch (const AppException& e) {
        emit errorOccurred(QString::fromUtf8(e.what()), "app");
    }
    catch (const std::exception& e) {
        emit errorOccurred(QString::fromUtf8(e.what()), "unknown");
    }
}
