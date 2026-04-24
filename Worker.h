/**
 * @file Worker.h
 * @brief Klasa robocza wykonująca ciężkie operacje w osobnym wątku Qt.
 *
 * Worker działa według wzorca "Worker Object" (QObject + moveToThread):
 *   - obiekt Worker tworzony jest w wątku głównym,
 *   - następnie przenoszony do workerThread_ przez moveToThread(),
 *   - sygnały emitowane przez MainWindow (przez QueuedConnection) wywołują
 *     sloty Workera w wątku roboczym – nie blokując UI.
 *
 * Worker podziela dostęp do GtfsParser i OllamaClient z wątkiem UI.
 * Jest to bezpieczne ponieważ:
 *   - GtfsParser po wczytaniu danych jest TYLKO DO ODCZYTU (brak zapisu),
 *   - OllamaClient utrzymuje oddzielne gniazdo TCP per wywołanie sendRequest(),
 *   - setupData() kończy się PRZED uruchomieniem wątku roboczego.
 *
 * @see MainWindow
 */

#ifndef WORKER_H
#define WORKER_H

#include <QObject>  // QObject – baza dla systemu sygnałów/slotów Qt
#include <QString>  // QString – Qt-owy łańcuch znaków (używany w sygnałach)

// Deklaracje wyprzedzające – unikamy włączania pełnych nagłówków w .h
class GtfsParser;
class OllamaClient;

/**
 * @brief Obiekt roboczy wykonujący operacje GTFS i LLM w wątku roboczym.
 *
 * @par Użycie:
 * @code
 * Worker* worker = new Worker(parser, ollama);
 * QThread* thread = new QThread();
 * worker->moveToThread(thread);
 * thread->start();
 *
 * // Wysłanie zadania do wątku roboczego (bezpieczne między wątkami):
 * emit requestSearchRoute("Kaponiera", "Dworzec");
 * @endcode
 */
class Worker : public QObject {
    Q_OBJECT

public:
    /**
     * @brief Konstruktor – przyjmuje wskaźniki do współdzielonych zasobów.
     * @param parser  Wskaźnik do załadowanego parsera GTFS (tylko do odczytu).
     * @param ollama  Wskaźnik do klienta Ollama (połączenie TCP per wywołanie).
     * @param parent  Wskaźnik do rodzica Qt (zazwyczaj nullptr przy moveToThread).
     */
    explicit Worker(GtfsParser* parser, OllamaClient* ollama, QObject* parent = nullptr);

public slots:
    /**
     * @brief Wyszukuje bezpośrednie połączenie i pyta model LLM o formatowanie.
     *
     * Wywoływany w wątku roboczym. Po zakończeniu emituje routeReady()
     * lub errorOccurred().
     *
     * @param from Nazwa przystanku startowego (wpisana przez użytkownika).
     * @param to   Nazwa przystanku docelowego (wpisana przez użytkownika).
     */
    void searchRoute(const QString& from, const QString& to);

    /**
     * @brief Pobiera najbliższe odjazdy z podanego przystanku.
     *
     * Wywoływany w wątku roboczym. Po zakończeniu emituje departuresReady()
     * lub errorOccurred().
     *
     * @param from Nazwa przystanku (wpisana przez użytkownika).
     */
    void getDepartures(const QString& from);

signals:
    /**
     * @brief Emitowany gdy wyszukiwanie trasy zakończy się sukcesem.
     * @param htmlResult Wynik sformatowany jako HTML (do wstawienia w QTextEdit).
     */
    void routeReady(const QString& htmlResult);

    /**
     * @brief Emitowany gdy pobieranie odjazdów zakończy się sukcesem.
     * @param htmlResult Wynik sformatowany jako HTML.
     */
    void departuresReady(const QString& htmlResult);

    /**
     * @brief Emitowany gdy podczas operacji wystąpi błąd.
     * @param message Komunikat błędu (z e.what()).
     * @param type    Typ błędu: "network", "gtfs", "app", "unknown".
     */
    void errorOccurred(const QString& message, const QString& type);

private:
    GtfsParser*   parser_; ///< Wskaźnik do parsera GTFS (współdzielony, tylko odczyt)
    OllamaClient* ollama_; ///< Wskaźnik do klienta Ollama (współdzielony)
};

#endif // WORKER_H
