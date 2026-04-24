#ifndef APPEXCEPTION_H
#define APPEXCEPTION_H

/**
 * @file AppException.h
 * @brief Hierarchia wyjątków aplikacji GoPoznań.
 *
 * Wszystkie wyjątki dziedziczą po AppException, który dziedziczy po std::runtime_error.
 * Dzięki temu można łapać błędy zarówno ogólnie (catch AppException) jak i konkretnie.
 */

#include <stdexcept>
#include <string>

/**
 * @brief Bazowy wyjątek aplikacji GoPoznań.
 *
 * Wszystkie inne wyjątki aplikacji dziedziczą po tej klasie.
 * Umożliwia pojedynczy blok `catch (const AppException&)` dla wszystkich błędów aplikacji.
 */
class AppException : public std::runtime_error {
public:
    /**
     * @brief Konstruktor z komunikatem błędu.
     * @param msg Opis błędu wyświetlany użytkownikowi.
     */
    explicit AppException(const std::string& msg) : std::runtime_error(msg) {}
};

/**
 * @brief Wyjątek zgłaszany przy błędach sieciowych (Ollama niedostępna).
 *
 * Rzucany przez OllamaClient gdy:
 * - nie można utworzyć gniazda TCP,
 * - serwer Ollama nie odpowiada na localhost:11434.
 *
 * @see OllamaClient
 */
class NetworkException : public AppException {
public:
    /**
     * @brief Konstruktor z komunikatem błędu sieciowego.
     * @param msg Opis problemu (np. port, kod błędu WSA).
     */
    explicit NetworkException(const std::string& msg) : AppException(msg) {}
};

/**
 * @brief Wyjątek zgłaszany przy błędach plików GTFS.
 *
 * Rzucany przez GtfsParser gdy plik GTFS nie istnieje lub nie można go otworzyć.
 *
 * @see GtfsParser
 */
class GtfsException : public AppException {
public:
    /**
     * @brief Konstruktor z komunikatem błędu GTFS.
     * @param msg Opis problemu (np. ścieżka do brakującego pliku).
     */
    explicit GtfsException(const std::string& msg) : AppException(msg) {}
};

/**
 * @brief Wyjątek zgłaszany przy błędach pobierania danych z internetu.
 *
 * Rzucany przez Downloader gdy pobieranie pliku GTFS lub
 * rozpakowywanie archiwum ZIP się nie powiedzie.
 *
 * @see Downloader
 */
class DownloadException : public AppException {
public:
    /**
     * @brief Konstruktor z komunikatem błędu pobierania.
     * @param msg Opis problemu (np. kod HRESULT, ścieżka do pliku).
     */
    explicit DownloadException(const std::string& msg) : AppException(msg) {}
};

#endif // APPEXCEPTION_H
