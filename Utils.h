#ifndef UTILS_H
#define UTILS_H

/**
 * @file Utils.h
 * @brief Funkcje pomocnicze wspólne dla całej aplikacji GoPoznań.
 *
 * Funkcje wyeksponowane w nagłówku (inline) aby mogły być:
 * - używane przez wiele modułów bez duplikacji kodu,
 * - pokryte testami jednostkowymi w klasie TstGtfsParser.
 */

#include <string>
#include <algorithm>

/**
 * @brief Usuwa cudzysłowy z łańcucha znaków (in-place).
 *
 * Używana przy parsowaniu plików CSV GTFS, gdzie pola mogą być
 * otoczone cudzysłowami (np. `"Rondo Kaponiera"`).
 *
 * @param s Referencja do łańcucha – modyfikowana w miejscu.
 */
inline void cleanString(std::string& s) {
    s.erase(std::remove(s.begin(), s.end(), '"'), s.end());
}

/**
 * @brief Zamienia wszystkie znaki łańcucha na małe litery.
 *
 * Używana do wyszukiwania przystanków bez rozróżniania wielkości liter
 * (case-insensitive search).
 *
 * @param s Łańcuch wejściowy (kopiowany przez wartość).
 * @return Łańcuch z małymi literami.
 */
inline std::string toLowerPl(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);
    return s;
}

/**
 * @brief Przycina czas z formatu `HH:MM:SS` do `HH:MM`.
 *
 * Używana przy wyświetlaniu godzin odjazdów w interfejsie.
 * Jeśli łańcuch jest krótszy niż 5 znaków, zwracany jest bez zmian.
 *
 * @param t Czas w formacie `HH:MM:SS` (lub krótszy).
 * @return Czas w formacie `HH:MM`.
 *
 * @par Przykład:
 * @code
 * trimToHHMM("14:30:00") // zwraca "14:30"
 * trimToHHMM("9:5")      // zwraca "9:5" (bez zmian)
 * @endcode
 */
inline std::string trimToHHMM(const std::string& t) {
    if (t.size() >= 5)
        return t.substr(0, 5);
    return t;
}

#endif // UTILS_H
