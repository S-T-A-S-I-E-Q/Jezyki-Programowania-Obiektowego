/**
 * @file GtfsParser.cpp
 * @brief Implementacja parsera danych GTFS (General Transit Feed Specification).
 *
 * Ten plik zawiera logikę wczytywania czterech plików GTFS:
 *   - stops.txt      – lista przystanków z id, nazwą i współrzędnymi GPS
 *   - routes.txt     – linie komunikacyjne (numer, typ: tramwaj/autobus)
 *   - trips.txt      – kursy (powiązanie kurs ↔ linia)
 *   - stop_times.txt – czasy odjazdów (powiązanie kurs ↔ przystanek ↔ godzina)
 *
 * Dane przechowywane są w mapach hashowalnych (unordered_map) dla szybkiego
 * dostępu O(1). Plik zawiera też funkcje wyszukiwania połączeń i odjazdów.
 */

// --- Nagłówki projektu ---
#include "GtfsParser.h"   // deklaracja klasy GtfsParser i struktur Stop, Route, StopTime
#include "AppException.h" // wyjątki: GtfsException (błąd pliku GTFS)
#include "Utils.h"        // funkcje pomocnicze: cleanString, toLowerPl, trimToHHMM

// --- Nagłówki standardowe C++ ---
#include <fstream>       // std::ifstream – otwieranie plików
#include <sstream>       // std::stringstream – parsowanie linii CSV
#include <iostream>      // std::cout – komunikaty diagnostyczne
#include <unordered_set> // std::unordered_set – zbiór unikalnych wartości (deduplication linii)
#include <ctime>         // std::time, std::localtime, std::strftime – aktualny czas systemowy

// =============================================================================
// parseStops – wczytuje plik stops.txt
// =============================================================================

void GtfsParser::parseStops(const std::string& filepath) {
    std::ifstream file(filepath); // otwórz plik do odczytu

    // Jeśli plik nie istnieje lub nie można go otworzyć – rzuć wyjątek GTFS
    if (!file.is_open())
        throw GtfsException("Nie mozna otworzyc pliku przystankow: " + filepath
                            + "\nCzy dane GTFS zostaly pobrane?");

    std::string line;
    std::getline(file, line); // pomiń pierwszą linię – nagłówek CSV (stop_id,stop_code,stop_name,...)

    // Czytaj kolejne linie pliku aż do końca
    while(std::getline(file, line)) {
        std::stringstream ss(line);  // zapakuj linię do strumienia, żeby parsować po przecinkach
        std::string token;
        std::vector<std::string> tokens; // kolekcja pól z bieżącej linii CSV

        // Podziel linię po przecinkach i wyczyść każde pole z cudzysłowów
        while(std::getline(ss, token, ',')) {
            cleanString(token);      // usuń znaki " z pola (patrz Utils.h)
            tokens.push_back(token); // dodaj pole do listy
        }

        // Format stops.txt: [0]=stop_id, [1]=stop_code, [2]=stop_name, [3]=stop_lat, [4]=stop_lon
        if(tokens.size() >= 5) {
            Stop stop;              // utwórz nową strukturę przystanku
            stop.id   = tokens[0]; // unikalny identyfikator przystanku (np. "KPNR")
            stop.name = tokens[2]; // nazwa czytelna dla użytkownika (np. "Rondo Kaponiera")

            // Zamień tekst na liczby zmiennoprzecinkowe; w razie błędu zostają domyślne 0
            try {
                stop.lat = std::stod(tokens[3]); // szerokość geograficzna
                stop.lon = std::stod(tokens[4]); // długość geograficzna
            } catch(...) {} // ignoruj błąd konwersji (pole puste lub błędne)

            stops_[stop.id] = stop; // zapisz przystanek w mapie (klucz: stop_id)
        }
    }
}

// =============================================================================
// parseRoutes – wczytuje plik routes.txt
// =============================================================================

void GtfsParser::parseRoutes(const std::string& filepath) {
    std::ifstream file(filepath); // otwórz plik do odczytu

    // Jeśli plik nie istnieje lub nie można go otworzyć – rzuć wyjątek
    if (!file.is_open())
        throw GtfsException("Nie mozna otworzyc pliku tras: " + filepath
                            + "\nCzy dane GTFS zostaly pobrane?");

    std::string line;
    std::getline(file, line); // pomiń nagłówek CSV

    while(std::getline(file, line)) {
        std::stringstream ss(line); // strumień do parsowania pól
        std::string token;
        std::vector<std::string> tokens;

        while(std::getline(ss, token, ',')) {
            cleanString(token);      // usuń cudzysłowy
            tokens.push_back(token); // zbierz pola
        }

        // Format routes.txt: [0]=route_id, [1]=agency_id, [2]=route_short_name,
        //                     [3]=route_long_name, [4]=route_desc, [5]=route_type
        if(tokens.size() >= 6) {
            Route route;
            route.route_id   = tokens[0]; // unikalny id linii w bazie
            route.short_name = tokens[2]; // numer widoczny dla pasażera (np. "12", "51")
            route.long_name  = tokens[3]; // pełna nazwa linii (np. "Franowo – Os. Sobieskiego")

            // route_type: 0 = tramwaj, 3 = autobus (standard GTFS)
            // W razie błędu konwersji (puste pole) domyślnie autobus (3)
            try { route.type = std::stoi(tokens[5]); } catch(...) { route.type = 3; }

            routes_[route.route_id] = route; // zapisz linię w mapie (klucz: route_id)
        }
    }
}

// =============================================================================
// parseTrips – wczytuje plik trips.txt
// =============================================================================

void GtfsParser::parseTrips(const std::string& filepath) {
    std::ifstream file(filepath); // otwórz plik do odczytu

    // Jeśli plik nie istnieje – rzuć wyjątek
    if (!file.is_open())
        throw GtfsException("Nie mozna otworzyc pliku kursow: " + filepath
                            + "\nCzy dane GTFS zostaly pobrane?");

    std::string line;
    std::getline(file, line); // pomiń nagłówek CSV

    while(std::getline(file, line)) {
        std::stringstream ss(line);
        std::string token;
        std::vector<std::string> tokens;

        while(std::getline(ss, token, ',')) {
            cleanString(token);
            tokens.push_back(token);
        }

        // Format trips.txt: [0]=route_id, [1]=service_id, [2]=trip_id, ...
        if(tokens.size() >= 3) {
            std::string route_id = tokens[0]; // do jakiej linii należy ten kurs
            std::string trip_id  = tokens[2]; // unikalny identyfikator kursu

            // Zapisz powiązanie trip_id → route_id
            // Dzięki temu dla danego kursu wiemy, jaka to linia (np. "12")
            trip_to_route_[trip_id] = route_id;
        }
    }
}

// =============================================================================
// parseStopTimes – wczytuje plik stop_times.txt (największy plik GTFS)
// =============================================================================

void GtfsParser::parseStopTimes(const std::string& filepath) {
    std::ifstream file(filepath); // otwórz plik do odczytu

    // Jeśli plik nie istnieje – rzuć wyjątek
    if (!file.is_open())
        throw GtfsException("Nie mozna otworzyc pliku czasow odjazdow: " + filepath
                            + "\nCzy dane GTFS zostaly pobrane?");

    std::string line;
    std::getline(file, line); // pomiń nagłówek CSV

    while(std::getline(file, line)) {
        std::stringstream ss(line);
        std::string token;
        std::vector<std::string> tokens;

        while(std::getline(ss, token, ',')) {
            cleanString(token);
            tokens.push_back(token);
        }

        // Format stop_times.txt: [0]=trip_id, [1]=arrival_time, [2]=departure_time,
        //                         [3]=stop_id, [4]=stop_sequence, ...
        if(tokens.size() >= 5) {
            StopTime st;
            st.trip_id        = tokens[0]; // do którego kursu należy ten wpis
            st.arrival_time   = tokens[1]; // czas przyjazdu (HH:MM:SS, może być >24h dla nocnych)
            st.departure_time = tokens[2]; // czas odjazdu (HH:MM:SS)
            st.stop_id        = tokens[3]; // na którym przystanku
            try { st.stop_sequence = std::stoi(tokens[4]); } catch(...) { st.stop_sequence = 0; }
            // stop_sequence = kolejność przystanku w kursie (1, 2, 3, ... n)

            // Dodaj wpis do mapy kurs → lista przystanków
            trip_stops_[st.trip_id].push_back(st);

            // Dodaj też odwrotne powiązanie: przystanek → lista kursów
            // Dzięki temu przy zapytaniu o przystanek wiemy jakie kursy przez niego przechodzą
            stop_to_trips_[st.stop_id].push_back(st.trip_id);
        }
    }

    // Po wczytaniu wszystkich wpisów posortuj przystanki w każdym kursie wg kolejności
    // (stop_sequence). Sortowanie jest konieczne, żeby poprawnie działało
    // wyszukiwanie „czy przystanek B jest PO przystanku A w tym kursie?"
    for(auto& pair : trip_stops_) {
        std::sort(pair.second.begin(), pair.second.end(), [](const StopTime& a, const StopTime& b){
            return a.stop_sequence < b.stop_sequence; // rosnąco po numerze sekwencji
        });
    }
}

// =============================================================================
// searchStops – wyszukuje przystanki pasujące do wpisanego tekstu
// =============================================================================

std::vector<Stop> GtfsParser::searchStops(const std::string& query) {
    std::vector<Stop> results;        // lista znalezionych przystanków
    std::string q = toLowerPl(query); // zamień zapytanie na małe litery (case-insensitive)

    // Podziel zapytanie na osobne słowa (np. "rondo kap" → ["rondo", "kap"])
    std::vector<std::string> words;
    std::stringstream ss(q);
    std::string word;
    while(ss >> word) {
        words.push_back(word);
    }

    // Przejdź przez wszystkie przystanki i sprawdź, czy każde słowo zapytania
    // pojawia się w nazwie przystanku (wszystkie słowa muszą pasować)
    for(const auto& pair : stops_) {
        std::string name = toLowerPl(pair.second.name); // nazwa przystanku małymi literami
        bool match = true;

        for(const auto& w : words) {
            if(name.find(w) == std::string::npos) { // słowo nie znalezione w nazwie
                match = false;
                break; // już nie pasuje – przejdź do następnego przystanku
            }
        }

        if(match) {
            results.push_back(pair.second); // dodaj pasujący przystanek do wyników
            if(results.size() >= 15) break; // ogranicz do 15 wyników (żeby nie przeładować UI)
        }
    }
    return results;
}

// =============================================================================
// findDirectRoute – szuka bezpośrednich linii między dwoma przystankami
// =============================================================================

std::string GtfsParser::findDirectRoute(const std::string& from_query, const std::string& to_query) {
    // Znajdź przystanki pasujące do obu wpisanych nazw
    auto from_stops = searchStops(from_query);
    auto to_stops   = searchStops(to_query);

    // Jeśli którykolwiek przystanek nie istnieje w bazie – zwróć komunikat błędu
    if(from_stops.empty()) return "Nie znaleziono przystanku poczatkowego " + from_query;
    if(to_stops.empty())   return "Nie znaleziono przystanku koncowego "    + to_query;

    std::vector<std::string>         found_routes;     // lista numerów znalezionych linii
    std::unordered_set<std::string>  seen_route_names; // zbiór unikalnych numerów (deduplication)

    // Dla każdego przystanku startowego pasującego do zapytania...
    for(const auto& fs : from_stops) {
        // Sprawdź, czy przez ten przystanek przejeżdża jakikolwiek kurs
        if(stop_to_trips_.find(fs.id) == stop_to_trips_.end()) continue;

        // Dla każdego kursu przechodzącego przez przystanek startowy...
        for(const std::string& trip_id : stop_to_trips_[fs.id]) {
            const auto& sequence = trip_stops_[trip_id]; // posortowana sekwencja przystanków kursu

            // Znajdź pozycję przystanku startowego w sekwencji
            int         from_seq  = -1;
            std::string from_time;

            for(const auto& st : sequence) {
                if(st.stop_id == fs.id) {
                    from_seq  = st.stop_sequence;  // numer kolejności przystanku startowego
                    from_time = st.departure_time; // czas odjazdu (na potrzeby przyszłej rozbudowy)
                    break;
                }
            }
            if(from_seq == -1) continue; // przystanek startowy nie jest w tej sekwencji – pomiń

            // Sprawdź, czy któryś z przystanków docelowych pojawia się PO przystanku startowym
            for(const auto& ts : to_stops) {
                for(const auto& st : sequence) {
                    // Warunek: ten sam przystanek docelowy I jest DALEJ w sekwencji (stop_sequence > from_seq)
                    if(st.stop_id == ts.id && st.stop_sequence > from_seq) {
                        // Znajdź numer linii dla tego kursu
                        std::string r_id   = trip_to_route_[trip_id];       // route_id kursu
                        std::string r_name = routes_[r_id].short_name;      // numer linii (np. "12")

                        // Dodaj linię do wyników tylko jeśli nie była już znaleziona (max 5 linii)
                        if(seen_route_names.find(r_name) == seen_route_names.end()
                           && seen_route_names.size() < 5) {
                            seen_route_names.insert(r_name); // zapamiętaj żeby uniknąć duplikatów
                            found_routes.push_back(r_name);  // dodaj do listy wynikowej
                        }
                    }
                }
            }
        }
    }

    // Jeśli żadna linia nie obsługuje tej trasy bezpośrednio
    if(found_routes.empty()) {
        return "Brak bezposrednich polaczen";
    }

    // Złącz numery linii w jeden ciąg rozdzielony przecinkami (np. "12, 51, 74")
    std::string result = "";
    int cnt = 0;
    for(const auto& r : seen_route_names) {
        if(cnt > 0) result += ", "; // separator
        result += r;
        cnt++;
    }
    return result;
}

// =============================================================================
// getNextDepartures – zwraca najbliższe odjazdy z podanego przystanku
// =============================================================================

std::string GtfsParser::getNextDepartures(const std::string& stop_query) {
    auto stops = searchStops(stop_query); // znajdź przystanki pasujące do nazwy
    if(stops.empty()) return "Nie znaleziono przystanku";

    // Pobierz aktualny czas lokalny w formacie HH:MM:SS (np. "14:32:00")
    std::time_t t   = std::time(nullptr);  // liczba sekund od epoch (1970-01-01)
    std::tm* now    = std::localtime(&t);  // zamień na lokalną datę/godzinę
    char buf[10];
    std::strftime(buf, sizeof(buf), "%H:%M:%S", now); // sformatuj jako "HH:MM:SS"
    std::string current_time = buf;

    // Lokalna struktura pomocnicza – reprezentuje jeden odjazd
    struct Dep {
        std::string route_name;    // numer linii (np. "12", "51")
        std::string time_full;     // HH:MM:SS – używane do porównania (które jest wcześniej)
        std::string time_display;  // HH:MM    – wyświetlane użytkownikowi
        int         type;          // 0 = tramwaj, 3 = autobus
    };

    std::vector<Dep>            trams; // odjazdy tramwajów
    std::vector<Dep>            buses; // odjazdy autobusów
    std::unordered_set<std::string> seen; // zbiór kluczy „linia_czas" – unikamy duplikatów

    // Dla każdego przystanku pasującego do zapytania...
    for(const auto& s : stops) {
        // Czy przez ten przystanek przejeżdżają jakieś kursy?
        if(stop_to_trips_.find(s.id) == stop_to_trips_.end()) continue;

        // Dla każdego kursu przez ten przystanek...
        for(const std::string& trip_id : stop_to_trips_[s.id]) {
            // Znajdź route_id kursu (potrzebne do poznania numeru linii i typu)
            auto it_r = trip_to_route_.find(trip_id);
            if(it_r == trip_to_route_.end()) continue; // nieznany kurs – pomiń

            // Znajdź dane linii (typ: tramwaj/autobus, numer)
            auto it_route = routes_.find(it_r->second);
            if(it_route == routes_.end()) continue;    // nieznana linia – pomiń
            const Route& r = it_route->second;

            // Przejdź przez przystanki kursu i znajdź wpis dla naszego przystanku
            for(const auto& st : trip_stops_[trip_id]) {
                if(st.stop_id == s.id) {
                    // Sprawdź czy odjazd jest w przyszłości (porównanie tekstowe działa dla HH:MM:SS)
                    if(st.departure_time >= current_time) {
                        // Klucz deduplication: "numer_linii_HH:MM:SS"
                        std::string key = r.short_name + "_" + st.departure_time;

                        if(seen.find(key) == seen.end()) { // jeśli ten odjazd nie był już dodany
                            seen.insert(key); // zapamiętaj klucz

                            Dep d;
                            d.route_name   = r.short_name;               // numer linii
                            d.time_full    = st.departure_time;          // pełny czas do sortowania
                            d.time_display = trimToHHMM(st.departure_time); // skrócony czas do wyświetlenia
                            d.type         = r.type;                      // 0=tramwaj, 3=autobus

                            // Rozdziel odjazdy na tramwaje i autobusy
                            if(r.type == 0) {
                                trams.push_back(d);
                            } else {
                                buses.push_back(d);
                            }
                        }
                    }
                    break; // znaleziono wpis dla tego przystanku – nie szukaj dalej
                }
            }
        }
    }

    // Komparator do sortowania odjazdów: najpierw po czasie, potem alfabetycznie po numerze linii
    auto cmp = [](const Dep& a, const Dep& b) {
        if(a.time_full != b.time_full) return a.time_full < b.time_full;
        return a.route_name < b.route_name;
    };

    std::sort(trams.begin(), trams.end(), cmp); // posortuj tramwaje rosnąco po czasie
    std::sort(buses.begin(), buses.end(), cmp); // posortuj autobusy rosnąco po czasie

    // Zbuduj wynikowy tekst – sekcja tramwajów (max 5 odjazdów)
    std::string result = "Dostepne tramwaje:\n";
    int t_cnt = 0;
    for(const auto& t : trams) {
        if(t_cnt >= 5) break;                             // pokazujemy maksymalnie 5 tramwajów
        result += t.route_name + " - " + t.time_display + "\n"; // np. "12 - 14:32"
        t_cnt++;
    }
    if(t_cnt == 0) result += "Brak\n"; // jeśli żaden tramwaj nie odjedzie już dzisiaj

    // Sekcja autobusów (max 5 odjazdów)
    result += "\nDostepne autobusy:\n";
    int b_cnt = 0;
    for(const auto& b : buses) {
        if(b_cnt >= 5) break;                             // pokazujemy maksymalnie 5 autobusów
        result += b.route_name + " - " + b.time_display + "\n"; // np. "51 - 14:35"
        b_cnt++;
    }
    if(b_cnt == 0) result += "Brak\n"; // jeśli żaden autobus nie odjedzie już dzisiaj

    return result;
}
