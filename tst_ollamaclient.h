#ifndef TST_OLLAMACLIENT_H
#define TST_OLLAMACLIENT_H

#include <QtTest>
#include "OllamaClient.h"
#include "AppException.h"

// ============================================================
// Testy jednostkowe OllamaClient – scenariusze bez sieci/serwera
// ============================================================
class TstOllamaClient : public QObject {
    Q_OBJECT

private slots:

    // Laczenie z zamknietym portem musi rzucic NetworkException
    void polaczenie_ZamkniętyPort_RzucaNetworkException() {
        // Port 19998 prawie na pewno nie nasluchuje
        OllamaClient client("localhost", 19998);
        QVERIFY_EXCEPTION_THROWN(
            client.askModel("qwen2.5:3b", "test"),
            NetworkException
        );
    }

    // Zly adres hosta rowniez musi rzucic NetworkException
    void polaczenie_ZlyHost_RzucaNetworkException() {
        OllamaClient client("192.0.2.1", 11434); // 192.0.2.x to zarezerwowane TEST-NET
        QVERIFY_EXCEPTION_THROWN(
            client.askModel("qwen2.5:3b", "test"),
            NetworkException
        );
    }

    // NetworkException jest podtypem AppException (integracja z hierarchia)
    void polaczenie_ZamkniętyPort_RzucaAppException() {
        OllamaClient client("localhost", 19997);
        QVERIFY_EXCEPTION_THROWN(
            client.askModel("qwen2.5:3b", "test"),
            AppException
        );
    }
};

#endif // TST_OLLAMACLIENT_H
