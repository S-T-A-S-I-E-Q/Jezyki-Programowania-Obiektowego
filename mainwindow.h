/**
 * @file mainwindow.h
 * @brief Główne okno interfejsu użytkownika aplikacji GoPoznań.
 *
 * Klasa łączy wszystkie komponenty aplikacji:
 *   - GtfsParser  – wyszukiwanie połączeń z lokalnych danych GTFS,
 *   - OllamaClient – komunikacja z modelem LLM,
 *   - Worker       – obiekt roboczy wykonujący ciężkie operacje w workerThread_,
 *   - Qt Widgets   – interfejs graficzny użytkownika.
 *
 * @par Wielowątkowość:
 * Wzorzec "Worker Object" – Worker przeniesiony do workerThread_ przez moveToThread().
 * Komunikacja UI ↔ Worker odbywa się wyłącznie przez sygnały Qt (QueuedConnection),
 * co jest automatycznie bezpieczne wątkowo.
 * Przyciski są dezaktywowane na czas operacji (zapobieganie podwójnemu kliknięciu).
 *
 * @par Obsługa błędów:
 * Błędy z wątku roboczego są odbierane przez slot onWorkerError() w wątku UI
 * i wyświetlane przez QMessageBox.
 *
 * @see Worker, GtfsParser, OllamaClient
 */

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

// --- Nagłówki Qt ---
#include <QMainWindow>  // klasa bazowa głównego okna Qt
#include <QLineEdit>    // pola tekstowe "Skąd" i "Dokąd"
#include <QPushButton>  // przyciski "Szukaj" i "Odjazdy"
#include <QTextEdit>    // obszar wyświetlania wyników (HTML)
#include <QLabel>       // etykiety opisowe i tytuł
#include <QThread>      // wątek roboczy Qt

// Deklaracje wyprzedzające – nie dołączamy pełnych nagłówków w .h (szybsza kompilacja)
class GtfsParser;
class OllamaClient;
class Worker;

/**
 * @brief Główne okno aplikacji GoPoznań z wielowątkowym przetwarzaniem.
 *
 * Zawiera formularz wyszukiwania (pola „Skąd" i „Dokąd"),
 * dwa przyciski akcji oraz obszar wyświetlania wyników w formacie HTML.
 * Ciężkie operacje (GTFS + LLM) delegowane są do osobnego wątku roboczego.
 */
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    /**
     * @brief Konstruktor głównego okna.
     *
     * Buduje interfejs Qt, tworzy Worker i wątek roboczy,
     * podpina sygnały/sloty między UI a wątkiem roboczym.
     *
     * @param parser  Wskaźnik do załadowanego parsera GTFS.
     * @param ollama  Wskaźnik do klienta Ollama (model LLM).
     * @param parent  Wskaźnik do okna nadrzędnego (opcjonalny).
     */
    explicit MainWindow(GtfsParser* parser, OllamaClient* ollama, QWidget* parent = nullptr);

    /**
     * @brief Destruktor – zatrzymuje wątek roboczy przed zniszczeniem okna.
     *
     * Wysyła sygnał quit() do wątku i czeka na jego zakończenie (wait()),
     * aby uniknąć dostępu do zwolnionej pamięci.
     */
    ~MainWindow();

signals:
    /**
     * @brief Sygnał wysyłany do Workera – żądanie wyszukania trasy.
     * @param from Nazwa przystanku startowego.
     * @param to   Nazwa przystanku docelowego.
     */
    void requestSearchRoute(const QString& from, const QString& to);

    /**
     * @brief Sygnał wysyłany do Workera – żądanie pobrania odjazdów.
     * @param from Nazwa przystanku.
     */
    void requestGetDepartures(const QString& from);

private slots:
    // --- Sloty przycisków (kliknięcia w wątku UI) ---

    /**
     * @brief Handler przycisku „Szukaj Połączenia".
     *
     * Waliduje pola formularza, dezaktywuje przyciski i emituje
     * requestSearchRoute() do wątku roboczego.
     */
    void onSearchRouteClicked();

    /**
     * @brief Handler przycisku „Najbliższe odjazdy".
     *
     * Waliduje pole „Skąd", dezaktywuje przyciski i emituje
     * requestGetDepartures() do wątku roboczego.
     */
    void onNextDeparturesClicked();

    // --- Sloty odbierające wyniki z wątku roboczego ---

    /**
     * @brief Odbiera gotowy wynik wyszukiwania trasy z wątku roboczego.
     * @param htmlResult Wynik jako HTML – wstawiany do resultArea_.
     */
    void onRouteReady(const QString& htmlResult);

    /**
     * @brief Odbiera gotowy wynik odjazdów z wątku roboczego.
     * @param htmlResult Wynik jako HTML – wstawiany do resultArea_.
     */
    void onDeparturesReady(const QString& htmlResult);

    /**
     * @brief Odbiera komunikat błędu z wątku roboczego.
     * @param message Opis błędu (z e.what()).
     * @param type    Typ błędu: "network", "gtfs", "app", "unknown".
     */
    void onWorkerError(const QString& message, const QString& type);

private:
    // --- Zasoby aplikacji (wstrzykiwane przez konstruktor) ---
    GtfsParser*   parser_; ///< Parser danych GTFS (współdzielony z Workerem, tylko odczyt)
    OllamaClient* ollama_; ///< Klient API Ollama (współdzielony z Workerem)

    // --- Wielowątkowość ---
    QThread* workerThread_; ///< Wątek roboczy Qt (przetrzymuje Worker podczas pracy)
    Worker*  worker_;       ///< Obiekt roboczy (przeniesiony do workerThread_)

    // --- Widgety interfejsu ---
    QLineEdit*   fromEdit_;          ///< Pole tekstowe „Skąd jedziesz?"
    QLineEdit*   toEdit_;            ///< Pole tekstowe „Dokąd jedziesz?"
    QPushButton* searchRouteBtn_;    ///< Przycisk „Szukaj Połączenia"
    QPushButton* nextDeparturesBtn_; ///< Przycisk „Najbliższe odjazdy"
    QTextEdit*   resultArea_;        ///< Obszar wyświetlania wyników (HTML)

    // --- Metoda pomocnicza ---

    /**
     * @brief Ustawia stan aktywności obu przycisków jednocześnie.
     *
     * Wywoływana przed operacją (false – blokuj) i po jej zakończeniu (true – odblokuj).
     * Zapobiega podwójnemu kliknięciu podczas trwającej operacji w wątku roboczym.
     *
     * @param enabled true = przyciski aktywne, false = przyciski wyszarzone i nieaktywne.
     */
    void setButtonsEnabled(bool enabled);
};

#endif // MAINWINDOW_H
