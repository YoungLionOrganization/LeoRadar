#include "scanner.h"

#include <QtTest>

class ScannerTests final : public QObject
{
    Q_OBJECT

private slots:
    void parsesAndNormalizesIpv4Cidr()
    {
        ScanRequest request;
        QString error;

        QVERIFY2(NetworkScanner::parseCidr("192.168.1.37/24", request, error),
                 qPrintable(error));
        QCOMPARE(request.network.toString(), QString("192.168.1.0"));
        QCOMPARE(request.prefixLength, 24);
    }

    void acceptsLargestSupportedNetwork()
    {
        ScanRequest request;
        QString error;

        QVERIFY2(NetworkScanner::parseCidr("10.0.0.1/20", request, error),
                 qPrintable(error));
        QCOMPARE(request.network.toString(), QString("10.0.0.0"));
        QCOMPARE(request.prefixLength, 20);
    }

    void rejectsMalformedCidr()
    {
        ScanRequest request;
        QString error;

        QVERIFY(!NetworkScanner::parseCidr("192.168.1.1", request, error));
        QVERIFY(!error.isEmpty());
    }

    void rejectsIpv6()
    {
        ScanRequest request;
        QString error;

        QVERIFY(!NetworkScanner::parseCidr("2001:db8::1/64", request, error));
        QVERIFY(!error.isEmpty());
    }

    void rejectsUnsupportedPrefixes()
    {
        ScanRequest request;
        QString error;

        QVERIFY(!NetworkScanner::parseCidr("192.168.1.1/19", request, error));
        QVERIFY(!NetworkScanner::parseCidr("192.168.1.1/31", request, error));
        QVERIFY(!NetworkScanner::parseCidr("192.168.1.1/33", request, error));
    }

    void rejectsInvalidIpv4Address()
    {
        ScanRequest request;
        QString error;

        QVERIFY(!NetworkScanner::parseCidr("999.168.1.1/24", request, error));
        QVERIFY(!error.isEmpty());
    }
};

QTEST_GUILESS_MAIN(ScannerTests)

#include "test_scanner.moc"
