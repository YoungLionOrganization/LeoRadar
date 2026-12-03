#include "oui_database.h"
#include <QtTest>
class OuiTests final: public QObject {
    Q_OBJECT
private slots:
    void parsesLocalDataWithoutGuessingRandomMacs() {
        OuiDatabase db;
        QVERIFY(db.load("00-11-22   (hex)   Example Devices\nMA-L,001133,\"Example, Inc.\",Address\n"));
        QCOMPARE(db.size(),2);
        QCOMPARE(db.lookup("00:11:22:aa:bb:cc"),QStringLiteral("Example Devices"));
        QCOMPARE(db.lookup("00-11-33-AA-BB-CC"),QStringLiteral("Example, Inc."));
        QVERIFY(db.lookup("02:11:22:aa:bb:cc").isEmpty());
        QVERIFY(db.lookup("01:11:22:aa:bb:cc").isEmpty());
        QVERIFY(db.lookup("invalid").isEmpty());
        QVERIFY(!db.load("invalid"));
        QCOMPARE(db.size(),2);
    }
};
QTEST_APPLESS_MAIN(OuiTests)
#include "test_oui_database.moc"
