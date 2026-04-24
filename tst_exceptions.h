#ifndef TST_EXCEPTIONS_H
#define TST_EXCEPTIONS_H

#include <QtTest>
#include "AppException.h"

// ===============================================================
// Testy jednostkowe hierarchii wyjatkow aplikacji (AppException)
// ===============================================================
class TstExceptions : public QObject {
    Q_OBJECT

private slots:

    // --- Polimorfizm: wyjatek pochodny musi byc lapalny jako bazowy ---

    void networkException_JestAppException() {
        bool zlapany = false;
        try {
            throw NetworkException("brak polaczenia z Ollama");
        } catch (const AppException& e) {
            zlapany = true;
            QVERIFY(QString(e.what()).contains("Ollama"));
        }
        QVERIFY2(zlapany, "NetworkException nie zostal zlapany jako AppException");
    }

    void gtfsException_JestAppException() {
        bool zlapany = false;
        try {
            throw GtfsException("brak pliku stops.txt");
        } catch (const AppException& e) {
            zlapany = true;
            QVERIFY(QString(e.what()).contains("stops.txt"));
        }
        QVERIFY2(zlapany, "GtfsException nie zostal zlapany jako AppException");
    }

    void downloadException_JestAppException() {
        bool zlapany = false;
        try {
            throw DownloadException("blad pobierania GTFS");
        } catch (const AppException& e) {
            zlapany = true;
            QVERIFY(QString(e.what()).contains("GTFS"));
        }
        QVERIFY2(zlapany, "DownloadException nie zostal zlapany jako AppException");
    }

    // --- Wszystkie wyjatki sa tez std::exception ---

    void appException_JestStdException() {
        bool zlapany = false;
        try {
            throw AppException("blad bazowy");
        } catch (const std::exception& e) {
            zlapany = true;
            QVERIFY(QString(e.what()).contains("bazowy"));
        }
        QVERIFY2(zlapany, "AppException nie zostal zlapany jako std::exception");
    }

    void networkException_JestStdException() {
        bool zlapany = false;
        try {
            throw NetworkException("siec");
        } catch (const std::exception&) {
            zlapany = true;
        }
        QVERIFY2(zlapany, "NetworkException nie jest std::exception");
    }

    // --- Tresc komunikatow ---

    void networkException_ZawieraTrescKomunikatu() {
        NetworkException ex("Port 11434 niedostepny");
        QCOMPARE(std::string(ex.what()), std::string("Port 11434 niedostepny"));
    }

    void gtfsException_ZawieraTrescKomunikatu() {
        GtfsException ex("Nie mozna otworzyc routes.txt");
        QCOMPARE(std::string(ex.what()), std::string("Nie mozna otworzyc routes.txt"));
    }

    void downloadException_ZawieraTrescKomunikatu() {
        DownloadException ex("HTTP 404");
        QCOMPARE(std::string(ex.what()), std::string("HTTP 404"));
    }

    // --- Wyjatek bardziej ogolny NIE powinien lapac konkretnych ---

    void konkretnyWyjatek_NieJestInnym() {
        bool nieprawidlowy = false;
        try {
            throw GtfsException("gtfs");
        } catch (const NetworkException&) {
            nieprawidlowy = true;  // To NIE powinno sie stac
        } catch (const GtfsException&) {
            // OK – poprawne zachowanie
        }
        QVERIFY2(!nieprawidlowy, "GtfsException zostal zlapany jako NetworkException!");
    }
};

#endif // TST_EXCEPTIONS_H
