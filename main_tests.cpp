// ===================================================================
// main_tests.cpp – punkt startowy wszystkich testow jednostkowych
//
// Uruchomienie:
//   Z Qt Creator:  Build > Run (wybierz target JPO2026_tests)
//   Z linii komend: .\build\JPO2026_tests.exe
//   Z CTest:       ctest --test-dir build -V
//
// Kazdy blok "QTest::qExec" to osobna klasa testowa z osobnym raportem.
// ===================================================================

#include <QCoreApplication>
#include <QTest>

#include "tst_gtfsparser.h"
#include "tst_exceptions.h"
#include "tst_ollamaclient.h"

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    int status = 0;

    // --- Testy parsera GTFS i funkcji pomocniczych ---
    TstGtfsParser gtfsSuite;
    status |= QTest::qExec(&gtfsSuite, argc, argv);

    // --- Testy hierarchii wyjatkow ---
    TstExceptions exSuite;
    status |= QTest::qExec(&exSuite, argc, argv);

    // --- Testy klienta Ollama (scenariusze bez serwera) ---
    TstOllamaClient ollamaSuite;
    status |= QTest::qExec(&ollamaSuite, argc, argv);

    // status == 0 oznacza WSZYSTKIE testy zdane (jak w szkole: 0 bledow = 5.0)
    return status;
}
