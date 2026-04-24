/**
 * @file mainwindow.cpp
 * @brief Implementacja głównego okna interfejsu użytkownika aplikacji GoPoznań.
 *
 * Ten plik zawiera:
 *   - konstruktor MainWindow – buduje UI, tworzy Worker i wątek roboczy, podpina sygnały
 *   - destruktor MainWindow  – bezpiecznie zatrzymuje wątek roboczy
 *   - onSearchRouteClicked() – walidacja + delegacja do wątku roboczego
 *   - onNextDeparturesClicked() – walidacja + delegacja do wątku roboczego
 *   - onRouteReady()         – odbiera wynik trasy z wątku roboczego i wyświetla w UI
 *   - onDeparturesReady()    – odbiera wynik odjazdów z wątku roboczego
 *   - onWorkerError()        – odbiera błąd z wątku roboczego i wyświetla QMessageBox
 *   - setButtonsEnabled()    – pomocnicza: blokuje/odblokowuje przyciski
 *
 * Wszystkie operacje GTFS i LLM wykonywane są w osobnym wątku (workerThread_).
 * Komunikacja UI ↔ Worker wyłącznie przez sygnały Qt (thread-safe QueuedConnection).
 */

// --- Nagłówki projektu ---
#include "mainwindow.h"   // deklaracja klasy MainWindow
#include "Worker.h"       // klasa robocza (operacje w wątku roboczym)
#include "GtfsParser.h"   // potrzebny do przekazania wskaźnika do Worker
#include "OllamaClient.h" // potrzebny do przekazania wskaźnika do Worker

// --- Nagłówki Qt ---
#include <QVBoxLayout>    // layout pionowy (elementy jeden pod drugim)
#include <QHBoxLayout>    // layout poziomy (elementy obok siebie)
#include <QMessageBox>    // okno dialogowe z komunikatem błędu
#include <QWidget>        // bazowy widget Qt (centralWidget)

// =============================================================================
// Konstruktor – buduje UI i inicjalizuje wątek roboczy
// =============================================================================

MainWindow::MainWindow(GtfsParser* parser, OllamaClient* ollama, QWidget* parent)
    : QMainWindow(parent),  // wywołanie konstruktora klasy bazowej QMainWindow
      parser_(parser),      // zapamiętaj wskaźnik do parsera GTFS
      ollama_(ollama)       // zapamiętaj wskaźnik do klienta Ollama
{
    // =========================================================================
    // 1. Konfiguracja okna
    // =========================================================================

    setWindowTitle("GoPoznań"); // tytuł paska tytułowego okna
    resize(680, 520);           // domyślny rozmiar okna (szerokość x wysokość)

    // =========================================================================
    // 2. Globalny stylesheet – ciemny motyw (dark mode)
    // =========================================================================
    this->setStyleSheet(
        // Tło całego okna – niemal czarny
        "QMainWindow { background-color: #0c0c0e; }"
        "QWidget      { background-color: #0c0c0e; color: #e8e8ed;"
        "               font-family: 'Segoe UI', system-ui, sans-serif; font-size: 13px; }"

        // Tytuł aplikacji (QLabel z objectName="titleLabel")
        "QLabel#titleLabel {"
        "  color: #e8e8ed; font-size: 22px; font-weight: 600;"
        "  letter-spacing: -0.3px; padding: 8px 0 2px 0;"
        "}"

        // Etykiety opisowe pól formularza
        "QLabel { color: #8e8e99; font-size: 11px; font-weight: 500;"
        "         letter-spacing: 0.5px; text-transform: uppercase; }"

        // Pola tekstowe (QLineEdit)
        "QLineEdit {"
        "  background-color: #1a1a1f; border: 1px solid rgba(255,255,255,0.07);"
        "  border-radius: 8px; padding: 7px 11px; color: #e8e8ed; font-size: 13px;"
        "  font-family: 'Segoe UI', system-ui, sans-serif;"
        "}"
        "QLineEdit:focus { border: 1px solid rgba(255,255,255,0.22); background-color: #1a1a1f; }"

        // Przycisk "Szukaj Połączenia" (objectName="searchBtn") – wyróżniony kolor
        "QPushButton#searchBtn {"
        "  background-color: #5b6af0; color: #ffffff; border: none;"
        "  border-radius: 8px; padding: 9px 20px; font-size: 13px; font-weight: 500;"
        "  font-family: 'Segoe UI', system-ui, sans-serif;"
        "}"
        "QPushButton#searchBtn:hover   { background-color: #6b79f5; }"
        "QPushButton#searchBtn:pressed { background-color: #4a58e0; }"
        "QPushButton#searchBtn:disabled { background-color: #2d2d36; color: #55555f; }" // wyszarzony gdy busy

        // Przycisk "Najbliższe odjazdy" (objectName="departuresBtn") – subtelny styl
        "QPushButton#departuresBtn {"
        "  background-color: #1a1a1f; color: #8e8e99;"
        "  border: 1px solid rgba(255,255,255,0.07); border-radius: 8px;"
        "  padding: 9px 20px; font-size: 13px; font-weight: 500;"
        "  font-family: 'Segoe UI', system-ui, sans-serif;"
        "}"
        "QPushButton#departuresBtn:hover   { background-color: #222228; color: #c8c8d0; }"
        "QPushButton#departuresBtn:pressed { background-color: #131316; }"
        "QPushButton#departuresBtn:disabled { color: #55555f; }" // wyszarzony gdy busy

        // Obszar wyników (QTextEdit – tylko do odczytu, renderuje HTML)
        "QTextEdit {"
        "  background-color: #131316; border: 1px solid rgba(255,255,255,0.07);"
        "  border-radius: 10px; padding: 12px 14px; color: #a0a0b0;"
        "  font-size: 13px; line-height: 1.7;"
        "  font-family: 'Segoe UI', system-ui, sans-serif;"
        "}"

        // Pasek przewijania – subtelny, cienki (6px)
        "QScrollBar:vertical            { background: #0c0c0e; width: 6px; border-radius: 3px; }"
        "QScrollBar::handle:vertical    { background: #2d2d36; border-radius: 3px; }"
        "QScrollBar::handle:vertical:hover { background: #55555f; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
    );

    // =========================================================================
    // 3. Budowa layoutu widgetów
    // =========================================================================

    QWidget* centralWidget = new QWidget(this); // Qt wymaga centralnego widgetu w QMainWindow
    setCentralWidget(centralWidget);             // ustaw jako centralny obszar okna

    QVBoxLayout* mainLayout = new QVBoxLayout(centralWidget); // główny layout pionowy
    mainLayout->setContentsMargins(20, 10, 20, 16); // marginesy (lewy, górny, prawy, dolny)
    mainLayout->setSpacing(10);                     // odstępy między elementami layoutu

    // --- Tytuł aplikacji ---
    QLabel* titleLabel = new QLabel("\U0001F68C GoPoznań", this); // 🚌 + tekst
    titleLabel->setObjectName("titleLabel"); // objectName dla selektora CSS #titleLabel
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(20); // rozmiar czcionki
    titleFont.setBold(true);    // pogrubienie
    titleLabel->setFont(titleFont);
    titleLabel->setAlignment(Qt::AlignCenter); // wyśrodkuj poziomo
    mainLayout->addWidget(titleLabel);

    // --- Wiersz "Skąd jedziesz?" ---
    QHBoxLayout* fromLayout = new QHBoxLayout();
    fromLayout->setSpacing(10);
    QLabel* fromLabel = new QLabel("Skąd jedziesz?", this);
    fromLabel->setFixedWidth(130);               // stała szerokość etykiety (wyrównanie kolumn)
    fromEdit_ = new QLineEdit(this);             // pole tekstowe (składowa klasy)
    fromEdit_->setPlaceholderText("np. Rondo Kaponiera");
    fromLayout->addWidget(fromLabel);
    fromLayout->addWidget(fromEdit_);
    mainLayout->addLayout(fromLayout);

    // --- Wiersz "Dokąd jedziesz?" ---
    QHBoxLayout* toLayout = new QHBoxLayout();
    toLayout->setSpacing(10);
    QLabel* toLabel = new QLabel("Dokąd jedziesz?", this);
    toLabel->setFixedWidth(130); // ta sama szerokość co etykieta "Skąd" (wyrównanie)
    toEdit_ = new QLineEdit(this);
    toEdit_->setPlaceholderText("np. Dworzec Główny");
    toLayout->addWidget(toLabel);
    toLayout->addWidget(toEdit_);
    mainLayout->addLayout(toLayout);

    // --- Wiersz przycisków ---
    QHBoxLayout* buttonsLayout = new QHBoxLayout();
    buttonsLayout->setSpacing(12);
    searchRouteBtn_ = new QPushButton("\U0001F50D  Szukaj Połączenia", this); // 🔍
    searchRouteBtn_->setObjectName("searchBtn"); // CSS selector #searchBtn
    nextDeparturesBtn_ = new QPushButton("\U0001F552  Najbliższe odjazdy", this); // 🕒
    nextDeparturesBtn_->setObjectName("departuresBtn");
    buttonsLayout->addWidget(searchRouteBtn_);
    buttonsLayout->addWidget(nextDeparturesBtn_);
    mainLayout->addLayout(buttonsLayout);

    // --- Obszar wyników ---
    resultArea_ = new QTextEdit(this); // pole wyświetlające wyniki (składowa klasy)
    resultArea_->setReadOnly(true);    // użytkownik nie może edytować wyników
    mainLayout->addWidget(resultArea_);

    // =========================================================================
    // 4. Inicjalizacja wątku roboczego (wzorzec Worker Object)
    // =========================================================================

    // Utwórz obiekt roboczy – przekaż współdzielone zasoby (wskaźniki)
    // parent=nullptr bo zaraz przeniesiemy go do workerThread_ (moveToThread wymaga nullptr)
    worker_ = new Worker(parser_, ollama_, nullptr);

    // Utwórz wątek Qt – puste pudełko na wątek (jeszcze nie uruchomiony)
    workerThread_ = new QThread(this); // this = parent, Qt zarządza pamięcią

    // Przenieś Worker do wątku roboczego
    // Od tego momentu sloty Workera będą wykonywane w workerThread_, nie w wątku UI
    worker_->moveToThread(workerThread_);

    // =========================================================================
    // 5. Podpięcie sygnałów i slotów
    //    Qt automatycznie używa QueuedConnection dla połączeń między wątkami
    // =========================================================================

    // Gdy wątek roboczy się kończy → automatycznie usuń Worker z pamięci
    connect(workerThread_, &QThread::finished, worker_, &QObject::deleteLater);

    // Żądania z UI → do Workera (wykonywane w wątku roboczym)
    connect(this,    &MainWindow::requestSearchRoute,   worker_, &Worker::searchRoute);
    connect(this,    &MainWindow::requestGetDepartures, worker_, &Worker::getDepartures);

    // Wyniki z Workera → do UI (wykonywane z powrotem w wątku UI)
    connect(worker_, &Worker::routeReady,       this, &MainWindow::onRouteReady);
    connect(worker_, &Worker::departuresReady,  this, &MainWindow::onDeparturesReady);
    connect(worker_, &Worker::errorOccurred,    this, &MainWindow::onWorkerError);

    // Kliknięcia przycisków → sloty w wątku UI
    connect(searchRouteBtn_,    &QPushButton::clicked, this, &MainWindow::onSearchRouteClicked);
    connect(nextDeparturesBtn_, &QPushButton::clicked, this, &MainWindow::onNextDeparturesClicked);

    // Uruchom wątek roboczy – Worker jest gotowy do odbierania sygnałów
    workerThread_->start();
}

// =============================================================================
// Destruktor – bezpieczne zatrzymanie wątku roboczego
// =============================================================================

MainWindow::~MainWindow() {
    // Powiedz wątkowi roboczemu żeby zakończył pętlę zdarzeń
    workerThread_->quit();
    // Poczekaj maksymalnie 3 sekundy na zakończenie wątku (unikamy zawieszenia)
    workerThread_->wait(3000);
    // Worker zostanie usunięty automatycznie przez sygnał finished → deleteLater
}

// =============================================================================
// setButtonsEnabled – pomocnicza: blokuje/odblokowuje przyciski podczas operacji
// =============================================================================

void MainWindow::setButtonsEnabled(bool enabled) {
    searchRouteBtn_->setEnabled(enabled);    // true = aktywny, false = wyszarzony
    nextDeparturesBtn_->setEnabled(enabled); // oba przyciski razem
}

// =============================================================================
// onSearchRouteClicked – slot przycisku "Szukaj Połączenia" (wątek UI)
// =============================================================================

void MainWindow::onSearchRouteClicked() {
    // Pobierz tekst z pól formularza
    QString from = fromEdit_->text(); // przystanek startowy
    QString to   = toEdit_->text();   // przystanek docelowy

    // Walidacja – oba pola muszą być wypełnione
    if (from.isEmpty() || to.isEmpty()) {
        QMessageBox::warning(this, "Błąd", "Wpisz stację początkową i końcową!");
        return; // nie deleguj do wątku roboczego
    }

    // Dezaktywuj przyciski – zapobiega podwójnemu kliknięciu podczas trwającej operacji
    setButtonsEnabled(false);

    // Pokaż komunikat ładowania – UI jest teraz responsywne (wątek roboczy działa w tle)
    resultArea_->setHtml(
        "<span style='color:#78909c;'>⏳ Szukam trasy z <b>" + from
        + "</b> do <b>" + to + "</b>…</span>"
    );

    // Wyemituj sygnał do wątku roboczego – Worker::searchRoute() zostanie wywołany
    // w workerThread_ (nie blokuje wątku UI)
    emit requestSearchRoute(from, to);
}

// =============================================================================
// onNextDeparturesClicked – slot przycisku "Najbliższe odjazdy" (wątek UI)
// =============================================================================

void MainWindow::onNextDeparturesClicked() {
    // Pobierz tekst z pola "Skąd" (odjazdy dotyczą jednego przystanku)
    QString from = fromEdit_->text();

    // Walidacja – pole musi być wypełnione
    if (from.isEmpty()) {
        QMessageBox::warning(this, "Błąd", "Wpisz stację aby sprawdzić odjazdy!");
        return;
    }

    // Dezaktywuj przyciski na czas operacji GTFS
    setButtonsEnabled(false);

    // Pokaż komunikat ładowania w obszarze wyników
    resultArea_->setHtml(
        "<span style='color:#78909c;'>⏳ Pobieram odjazdy z: <b>" + from + "</b>…</span>"
    );

    // Wyemituj sygnał do wątku roboczego – Worker::getDepartures() wykona się w tle
    emit requestGetDepartures(from);
}

// =============================================================================
// onRouteReady – odbiera wynik trasy z wątku roboczego (wątek UI)
// =============================================================================

void MainWindow::onRouteReady(const QString& htmlResult) {
    // Ten slot wywoływany jest w wątku UI (przez QueuedConnection) – można bezpiecznie
    // modyfikować widgety Qt (tylko wątek UI może modyfikować UI!)
    resultArea_->setHtml(htmlResult); // wyświetl wynik jako HTML
    setButtonsEnabled(true);          // reaktywuj przyciski – operacja zakończona
}

// =============================================================================
// onDeparturesReady – odbiera wynik odjazdów z wątku roboczego (wątek UI)
// =============================================================================

void MainWindow::onDeparturesReady(const QString& htmlResult) {
    resultArea_->setHtml(htmlResult); // wyświetl wynik jako HTML
    setButtonsEnabled(true);          // reaktywuj przyciski
}

// =============================================================================
// onWorkerError – odbiera błąd z wątku roboczego (wątek UI)
// =============================================================================

void MainWindow::onWorkerError(const QString& message, const QString& type) {
    // Wyświetl błąd w obszarze wyników (czerwony kolor)
    resultArea_->setHtml(
        "<span style='color:#ef5350;'>⚠ " + message + "</span>"
    );

    // Dobierz tytuł i powagę okna dialogowego w zależności od typu błędu
    if (type == "network") {
        // Błąd sieciowy – Ollama nie odpowiada
        QMessageBox::critical(this, "Błąd połączenia z AI", message);
    } else if (type == "gtfs") {
        // Błąd pliku GTFS – brak lub uszkodzone dane rozkładowe
        QMessageBox::critical(this, "Błąd danych GTFS", message);
    } else if (type == "app") {
        // Inny błąd aplikacji z hierarchii AppException
        QMessageBox::warning(this, "Błąd aplikacji", message);
    } else {
        // Nieoczekiwany błąd systemowy
        QMessageBox::critical(this, "Nieoczekiwany błąd", message);
    }

    setButtonsEnabled(true); // reaktywuj przyciski nawet po błędzie (użytkownik może spróbować ponownie)
}
