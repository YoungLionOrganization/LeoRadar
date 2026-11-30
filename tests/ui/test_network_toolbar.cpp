#include "network_toolbar.h"

#include <QComboBox>
#include <QPushButton>
#include <QtTest>

class NetworkToolbarTests final : public QObject
{
    Q_OBJECT

private slots:
    void exposesNetworkAndScanControls()
    {
        NetworkToolbar toolbar;
        QVERIFY(toolbar.interfaceCombo());
        QVERIFY(toolbar.refreshButton());
        QVERIFY(toolbar.scanButton());
        QVERIFY(toolbar.stopButton());

        QCOMPARE(toolbar.objectName(), QStringLiteral("Topbar"));
        QCOMPARE(toolbar.interfaceCombo()->accessibleName(),
                 QStringLiteral("Taranacak ağ adaptörü"));
        QCOMPARE(toolbar.interfaceCombo()->minimumWidth(), 190);
        QCOMPARE(toolbar.refreshButton()->accessibleName(),
                 QStringLiteral("Ağ arayüzlerini yenile"));
        QCOMPARE(toolbar.scanButton()->text(), QStringLiteral("Taramayı başlat"));
        QCOMPARE(toolbar.scanButton()->objectName(), QStringLiteral("Primary"));
        QCOMPARE(toolbar.stopButton()->text(), QStringLiteral("Durdur"));
        QVERIFY(!toolbar.stopButton()->isEnabled());
    }
};

QTEST_MAIN(NetworkToolbarTests)
#include "test_network_toolbar.moc"
