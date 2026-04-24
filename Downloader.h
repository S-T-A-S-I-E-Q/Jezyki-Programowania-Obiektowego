#ifndef DOWNLOADER_H
#define DOWNLOADER_H

/**
 * @file Downloader.h
 * @brief Pobieranie i rozpakowywanie paczki GTFS z serwera ZTM Poznań.
 *
 * Klasa używa WinAPI (urlmon.lib) do pobierania pliku ZIP przez HTTP
 * oraz PowerShell (`Expand-Archive`) do jego rozpakowywania.
 *
 * @note Operacje tej klasy wymagają połączenia z internetem.
 *       Dane GTFS pobierane są jednorazowo – po pobraniu aplikacja
 *       działa w pełni offline.
 *
 * @throws DownloadException gdy pobieranie lub rozpakowywanie się nie powiedzie.
 */

#include <string>

/**
 * @brief Narzędzie do pobierania i rozpakowywania danych GTFS.
 *
 * Wszystkie metody są statyczne – klasa pełni rolę przestrzeni nazw
 * dla operacji pobierania danych.
 */
class Downloader {
public:
    /**
     * @brief Pobiera plik GTFS z podanego URL i zapisuje go lokalnie.
     *
     * Używa WinAPI `URLDownloadToFileW` (urlmon.lib) do pobrania pliku.
     *
     * @param url        Adres URL pliku do pobrania (np. URL ZTM Poznań).
     * @param outputPath Ścieżka docelowa zapisanego pliku (np. "data/ZTMPoznanGTFS.zip").
     * @return `true` jeśli pobieranie się powiodło.
     * @throws DownloadException gdy pobieranie się nie powiedzie (z kodem HRESULT).
     */
    static bool downloadGTFS(const std::string& url, const std::string& outputPath);

    /**
     * @brief Rozpakowuje archiwum ZIP do wskazanego katalogu.
     *
     * Używa PowerShell (`Expand-Archive`) do rozpakowania – nie wymaga
     * zewnętrznych bibliotek do obsługi ZIP.
     *
     * @param zipPath    Ścieżka do archiwum ZIP.
     * @param extractDir Katalog docelowy rozpakowywania.
     * @return `true` jeśli rozpakowywanie się powiodło.
     * @throws DownloadException gdy rozpakowywanie się nie powiedzie.
     */
    static bool extractZIP(const std::string& zipPath, const std::string& extractDir);
};

#endif // DOWNLOADER_H
