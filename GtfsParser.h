#ifndef GTFSPARSER_H
#define GTFSPARSER_H

/**
 * @file GtfsParser.h
 * @brief Parser danych GTFS (General Transit Feed Specification) ZTM Poznań.
 *
 * Moduł odpowiedzialny za wczytywanie i przeszukiwanie danych rozkładowych
 * w formacie GTFS. Dane są przechowywane w pamięci w postaci map hashowalnych
 * dla szybkiego dostępu.
 *
 * @par Pliki GTFS obsługiwane przez parser:
 * - `stops.txt`      – przystanki (id, nazwa, współrzędne GPS)
 * - `routes.txt`     – linie (numer, typ: tramwaj/autobus)
 * - `trips.txt`      – kursy (powiązanie kurs ↔ linia)
 * - `stop_times.txt` – czasy odjazdów (powiązanie kurs ↔ przystanek ↔ godzina)
 *
 * @see AppException, GtfsException
 */

#include <string>
#include <vector>
#include <unordered_map>

/**
 * @brief Reprezentacja przystanku komunikacji miejskiej.
 */
struct Stop {
    std::string id;    ///< Unikalny identyfikator przystanku (np. "KPNR")
    std::string name;  ///< Nazwa przystanku (np. "Rondo Kaponiera")
    double lat = 0;    ///< Szerokość geograficzna (WGS84)
    double lon = 0;    ///< Długość geograficzna (WGS84)
};

/**
 * @brief Reprezentacja jednego wpisu czasu odjazdu z kursu.
 */
struct StopTime {
    std::string trip_id;        ///< Identyfikator kursu
    std::string arrival_time;   ///< Czas przyjazdu (HH:MM:SS, może przekraczać 24h)
    std::string departure_time; ///< Czas odjazdu (HH:MM:SS)
    std::string stop_id;        ///< Identyfikator przystanku
    int stop_sequence = 0;      ///< Kolejność przystanku w kursie
};

/**
 * @brief Reprezentacja linii komunikacyjnej (trasy).
 */
struct Route {
    std::string route_id;    ///< Unikalny identyfikator linii
    std::string short_name;  ///< Numer linii widoczny dla pasażera (np. "12", "51")
    std::string long_name;   ///< Pełna nazwa linii
    int type = 3;            ///< Typ: 0 = tramwaj, 3 = autobus (standard GTFS)
};

/**
 * @brief Klasa parsująca i przeszukująca dane GTFS komunikacji miejskiej Poznania.
 *
 * Dane wczytywane są jednorazowo przy starcie aplikacji i przechowywane
 * w pamięci w postaci map hashowalnych (unordered_map) dla O(1) dostępu.
 *
 * @par Przykład użycia:
 * @code
 * GtfsParser parser;
 * parser.parseStops("data/gtfs/stops.txt");
 * parser.parseRoutes("data/gtfs/routes.txt");
 * parser.parseTrips("data/gtfs/trips.txt");
 * parser.parseStopTimes("data/gtfs/stop_times.txt");
 *
 * std::string result = parser.findDirectRoute("Kaponiera", "Dworzec");
 * @endcode
 *
 * @throws GtfsException gdy którykolwiek z plików nie może zostać otwarty.
 */
class GtfsParser {
public:
    /**
     * @brief Wczytuje przystanki z pliku stops.txt.
     * @param filepath Ścieżka do pliku stops.txt.
     * @throws GtfsException Gdy plik nie istnieje lub nie można go otworzyć.
     */
    void parseStops(const std::string& filepath);

    /**
     * @brief Wczytuje linie komunikacyjne z pliku routes.txt.
     * @param filepath Ścieżka do pliku routes.txt.
     * @throws GtfsException Gdy plik nie istnieje lub nie można go otworzyć.
     */
    void parseRoutes(const std::string& filepath);

    /**
     * @brief Wczytuje kursy z pliku trips.txt (powiązania kurs ↔ linia).
     * @param filepath Ścieżka do pliku trips.txt.
     * @throws GtfsException Gdy plik nie istnieje lub nie można go otworzyć.
     */
    void parseTrips(const std::string& filepath);

    /**
     * @brief Wczytuje czasy odjazdów z pliku stop_times.txt.
     *
     * Po wczytaniu sortuje odjazdy w każdym kursie według stop_sequence.
     *
     * @param filepath Ścieżka do pliku stop_times.txt.
     * @throws GtfsException Gdy plik nie istnieje lub nie można go otworzyć.
     */
    void parseStopTimes(const std::string& filepath);

    /**
     * @brief Wyszukuje przystanki pasujące do zapytania tekstowego.
     *
     * Wyszukiwanie jest case-insensitive i obsługuje wiele słów kluczowych
     * (wszystkie muszą wystąpić w nazwie przystanku).
     * Zwraca maksymalnie 15 wyników.
     *
     * @param query Fraza do wyszukania (np. "rondo kaponiera").
     * @return Wektor pasujących przystanków (max 15).
     */
    std::vector<Stop> searchStops(const std::string& query);

    /**
     * @brief Wyszukuje bezpośrednie połączenia między dwoma przystankami.
     *
     * Algorytm przeszukuje wszystkie kursy zatrzymujące się na przystanku
     * początkowym i sprawdza, czy w tej samej sekwencji (po przystanku startowym)
     * pojawia się przystanek docelowy.
     *
     * @param from_query Nazwa lub fragment nazwy przystanku początkowego.
     * @param to_query   Nazwa lub fragment nazwy przystanku końcowego.
     * @return Łańcuch z numerami linii (np. "12, 51") lub komunikat o braku połączeń.
     */
    std::string findDirectRoute(const std::string& from_query, const std::string& to_query);

    /**
     * @brief Zwraca najbliższe odjazdy z podanego przystanku.
     *
     * Pobiera aktualny czas systemowy i filtruje odjazdy, które jeszcze
     * nie minęły. Wyniki dzielone są na sekcje: tramwaje i autobusy.
     * Wyświetlane są maksymalnie 5 odjazdy każdego typu.
     *
     * @param stop_query Nazwa lub fragment nazwy przystanku.
     * @return Sformatowany tekst z odjazdami tramwajów i autobusów.
     */
    std::string getNextDepartures(const std::string& stop_query);

private:
    std::unordered_map<std::string, Stop>                    stops_;         ///< Mapa: stop_id -> Stop
    std::unordered_map<std::string, Route>                   routes_;        ///< Mapa: route_id -> Route
    std::unordered_map<std::string, std::string>             trip_to_route_; ///< Mapa: trip_id -> route_id
    std::unordered_map<std::string, std::vector<StopTime>>   trip_stops_;    ///< Mapa: trip_id -> [StopTime]
    std::unordered_map<std::string, std::vector<std::string>> stop_to_trips_; ///< Mapa: stop_id -> [trip_id]
};

#endif // GTFSPARSER_H
