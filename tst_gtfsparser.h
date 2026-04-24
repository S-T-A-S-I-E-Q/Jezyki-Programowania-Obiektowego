#ifndef TST_GTFSPARSER_H
#define TST_GTFSPARSER_H

#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QTextStream>
#include "GtfsParser.h"
#include "AppException.h"
#include "Utils.h"

// =======================================================
// Testy jednostkowe dla GtfsParser oraz funkcji z Utils.h
// =======================================================
class TstGtfsParser : public QObject {
    Q_OBJECT

    QTemporaryDir dir_;

    // Pomocnik: zapisuje plik testowy do katalogu tymczasowego
    void write(const QString& name, const QString& content) {
        QFile f(dir_.filePath(name));
        f.open(QIODevice::WriteOnly | QIODevice::Text);
        QTextStream(&f) << content;
    }

    // Pomocnik: tworzy parser z pelnym zestawem danych testowych
    GtfsParser makeParser() {
        GtfsParser p;
        p.parseStops (dir_.filePath("stops.txt"    ).toStdString());
        p.parseRoutes(dir_.filePath("routes.txt"   ).toStdString());
        p.parseTrips (dir_.filePath("trips.txt"    ).toStdString());
        p.parseStopTimes(dir_.filePath("stop_times.txt").toStdString());
        return p;
    }

private slots:
    // Uruchamia sie RAZ przed wszystkimi testami – tworzy syntetyczne pliki GTFS
    void initTestCase() {
        QVERIFY2(dir_.isValid(), "Nie mozna utworzyc katalogu tymczasowego");

        // Trzy przystanki
        write("stops.txt",
            "stop_id,stop_code,stop_name,stop_lat,stop_lon\n"
            "S1,,Rondo Kaponiera,52.4064,16.9252\n"
            "S2,,Dworzec Glowny,52.4019,16.9252\n"
            "S3,,Osiedle Lecha,52.4100,16.9300\n"
        );
        // Dwie linie: tramwaj (type=0) i autobus (type=3)
        write("routes.txt",
            "route_id,agency_id,route_short_name,route_long_name,route_desc,route_type\n"
            "R1,,12,Tramwaj numer 12,,0\n"
            "R2,,51,Autobus numer 51,,3\n"
        );
        // Dwa kursy: T1=S1->S2 linia 12, T2=S1->S3 linia 51
        write("trips.txt",
            "route_id,service_id,trip_id\n"
            "R1,SVC,T1\n"
            "R2,SVC,T2\n"
        );
        // Godziny 23:50-23:57 – beda w przyszlosci podczas testow
        write("stop_times.txt",
            "trip_id,arrival_time,departure_time,stop_id,stop_sequence\n"
            "T1,23:50:00,23:50:00,S1,1\n"
            "T1,23:55:00,23:55:00,S2,2\n"
            "T2,23:52:00,23:52:00,S1,1\n"
            "T2,23:57:00,23:57:00,S3,2\n"
        );
    }

    // --- Utils: trimToHHMM ---

    void trimToHHMM_PelnyFormat() {
        QCOMPARE(trimToHHMM("14:30:00"), std::string("14:30"));
    }

    void trimToHHMM_KrotszaNizPiec() {
        QCOMPARE(trimToHHMM("9:5"), std::string("9:5"));
    }

    void trimToHHMM_DokładniePiec() {
        QCOMPARE(trimToHHMM("23:59"), std::string("23:59"));
    }

    // --- Utils: toLowerPl ---

    void toLowerPl_ZamieniaWielkieLitery() {
        QCOMPARE(toLowerPl("KAPONIERA"), std::string("kaponiera"));
    }

    void toLowerPl_MixedCase() {
        QCOMPARE(toLowerPl("Rondo Kaponiera"), std::string("rondo kaponiera"));
    }

    // --- parseStops ---

    void parseStops_WczytujeNazwePrzystanku() {
        GtfsParser p;
        p.parseStops(dir_.filePath("stops.txt").toStdString());
        auto stops = p.searchStops("Kaponiera");
        QCOMPARE((int)stops.size(), 1);
        QCOMPARE(stops[0].name, std::string("Rondo Kaponiera"));
    }

    void parseStops_WczytujeWspolrzedne() {
        GtfsParser p;
        p.parseStops(dir_.filePath("stops.txt").toStdString());
        auto stops = p.searchStops("Kaponiera");
        QVERIFY(stops[0].lat > 52.0 && stops[0].lat < 53.0);
        QVERIFY(stops[0].lon > 16.0 && stops[0].lon < 17.0);
    }

    void parseStops_BrakPliku_RzucaGtfsException() {
        GtfsParser p;
        QVERIFY_EXCEPTION_THROWN(
            p.parseStops("/sciezka/ktora/nie/istnieje/stops.txt"),
            GtfsException
        );
    }

    // --- parseRoutes ---

    void parseRoutes_BrakPliku_RzucaGtfsException() {
        GtfsParser p;
        QVERIFY_EXCEPTION_THROWN(
            p.parseRoutes("/sciezka/ktora/nie/istnieje/routes.txt"),
            GtfsException
        );
    }

    // --- parseTrips ---

    void parseTrips_BrakPliku_RzucaGtfsException() {
        GtfsParser p;
        QVERIFY_EXCEPTION_THROWN(
            p.parseTrips("/sciezka/ktora/nie/istnieje/trips.txt"),
            GtfsException
        );
    }

    // --- parseStopTimes ---

    void parseStopTimes_BrakPliku_RzucaGtfsException() {
        GtfsParser p;
        QVERIFY_EXCEPTION_THROWN(
            p.parseStopTimes("/sciezka/ktora/nie/istnieje/stop_times.txt"),
            GtfsException
        );
    }

    // --- searchStops ---

    void searchStops_BrakWyniku_ZwracaPusta() {
        GtfsParser p;
        p.parseStops(dir_.filePath("stops.txt").toStdString());
        QVERIFY(p.searchStops("XXXXNIEISTNIEJE").empty());
    }

    void searchStops_WieleSlowKluczowych() {
        GtfsParser p;
        p.parseStops(dir_.filePath("stops.txt").toStdString());
        auto stops = p.searchStops("rondo kaponiera");
        QVERIFY(!stops.empty());
        QCOMPARE(stops[0].name, std::string("Rondo Kaponiera"));
    }

    void searchStops_CaseInsensitive() {
        GtfsParser p;
        p.parseStops(dir_.filePath("stops.txt").toStdString());
        QVERIFY(!p.searchStops("KAPONIERA").empty());
        QVERIFY(!p.searchStops("kaponiera").empty());
    }

    void searchStops_CzesciowyNazwa() {
        GtfsParser p;
        p.parseStops(dir_.filePath("stops.txt").toStdString());
        // "kapon" jest fragmentem "Kaponiera"
        QVERIFY(!p.searchStops("kapon").empty());
    }

    // --- findDirectRoute ---

    void findDirectRoute_ZnajdujeTrameLinii12() {
        GtfsParser p = makeParser();
        std::string wynik = p.findDirectRoute("Kaponiera", "Dworzec");
        QVERIFY(wynik.find("12") != std::string::npos);
    }

    void findDirectRoute_ZnajdujeAutobusLinii51() {
        GtfsParser p = makeParser();
        std::string wynik = p.findDirectRoute("Kaponiera", "Osiedle");
        QVERIFY(wynik.find("51") != std::string::npos);
    }

    void findDirectRoute_BrakBezposredniegoPolaczenia() {
        GtfsParser p = makeParser();
        // S2 (Dworzec) -> S3 (Osiedle Lecha) – brak bezposredniego kursu
        std::string wynik = p.findDirectRoute("Dworzec", "Osiedle");
        QVERIFY(wynik.find("Brak") != std::string::npos);
    }

    void findDirectRoute_NieznanyPrzystanekPoczatkowy() {
        GtfsParser p = makeParser();
        std::string wynik = p.findDirectRoute("NieznanyXXX", "Dworzec");
        QVERIFY(wynik.find("Nie znaleziono") != std::string::npos);
    }

    void findDirectRoute_NieznanyPrzystanekKoncowy() {
        GtfsParser p = makeParser();
        std::string wynik = p.findDirectRoute("Kaponiera", "NieznanyXXX");
        QVERIFY(wynik.find("Nie znaleziono") != std::string::npos);
    }

    // --- getNextDepartures ---

    void getNextDepartures_ZwracaSekcjeTramwajow() {
        GtfsParser p = makeParser();
        std::string wynik = p.getNextDepartures("Kaponiera");
        QVERIFY(wynik.find("tramwaje") != std::string::npos);
    }

    void getNextDepartures_ZwracaSekcjeAutobusow() {
        GtfsParser p = makeParser();
        std::string wynik = p.getNextDepartures("Kaponiera");
        QVERIFY(wynik.find("autobusy") != std::string::npos);
    }

    void getNextDepartures_NieznanyPrzystanek() {
        GtfsParser p = makeParser();
        std::string wynik = p.getNextDepartures("NieznanyXXX");
        QVERIFY(wynik.find("Nie znaleziono") != std::string::npos);
    }
};

#endif // TST_GTFSPARSER_H
