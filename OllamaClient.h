#ifndef OLLAMACLIENT_H
#define OLLAMACLIENT_H

/**
 * @file OllamaClient.h
 * @brief Klient REST API do komunikacji z lokalnym serwerem Ollama.
 *
 * Klasa realizuje komunikację z serwerem Ollama przez surowe gniazdo TCP (Winsock2),
 * wysyłając żądania HTTP POST na endpoint `/api/generate`.
 *
 * @par REST API Ollama:
 * - Endpoint: `POST http://localhost:11434/api/generate`
 * - Format żądania (JSON):
 * @code
 * {
 *   "model":  "qwen2.5:3b",
 *   "prompt": "<treść promptu>",
 *   "stream": true
 * }
 * @endcode
 * - Odpowiedź streamingowa: kolejne obiekty JSON z polem `"response"`.
 *
 * @par Model LLM:
 * Domyślnie używany model to **qwen2.5:3b** (Qwen 2.5, 3 miliardy parametrów).
 * Jest to mały, wydajny model działający lokalnie bez dostępu do internetu.
 *
 * @see NetworkException – rzucany gdy Ollama nie odpowiada.
 * @see https://github.com/ollama/ollama/blob/main/docs/api.md
 */

#include <string>

/**
 * @brief Klient komunikujący się z API serwera Ollama przez HTTP/TCP.
 *
 * Używa surowego Winsock2 (bez dodatkowych bibliotek HTTP) do wysyłania
 * żądań POST i odbierania streamingowych odpowiedzi z modelu LLM.
 *
 * @throws NetworkException gdy gniazdo nie może zostać utworzone
 *         lub serwer Ollama nie odpowiada.
 */
class OllamaClient {
public:
    /**
     * @brief Konstruktor – inicjalizuje Winsock i przechowuje adres serwera.
     * @param host Adres hosta (domyślnie "localhost").
     * @param port Port serwera Ollama (domyślnie 11434).
     */
    OllamaClient(const std::string& host, int port);

    /**
     * @brief Wysyła prompt do modelu LLM i zwraca jego odpowiedź.
     *
     * Buduje żądanie HTTP POST, wysyła je do Ollama i scala
     * streamingowe fragmenty odpowiedzi w jeden łańcuch tekstowy.
     *
     * @param model  Nazwa modelu (np. "qwen2.5:3b").
     * @param prompt Treść promptu (user prompt) wysyłanego do modelu.
     * @return Pełna odpowiedź modelu jako łańcuch tekstowy.
     * @throws NetworkException gdy nie można połączyć się z serwerem Ollama.
     */
    std::string askModel(const std::string& model, const std::string& prompt);

private:
    std::string host_; ///< Adres hosta serwera Ollama
    int port_;         ///< Port serwera Ollama

    /**
     * @brief Wysyła surowe żądanie HTTP i odbiera odpowiedź.
     * @param body Treść żądania HTTP (JSON).
     * @return Surowa odpowiedź HTTP z wyekstrahowaną treścią modelu.
     * @throws NetworkException gdy połączenie TCP się nie powiedzie.
     */
    std::string sendRequest(const std::string& body);
};

#endif // OLLAMACLIENT_H
