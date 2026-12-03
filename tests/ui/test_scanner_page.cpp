#include "scanner_page.h"

#include "scanner.h"

#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QSpinBox>
#include <QtTest>

class ScannerPageTests final : public QObject
{
    Q_OBJECT

private slots:
    void exposesValidatedTargetAndTimeoutControls()
    {
        ScannerPage page;
        QVERIFY(page.targetEdit());
        QVERIFY(page.timeoutSpinBox());

        QCOMPARE(page.targetEdit()->placeholderText(), QStringLiteral("192.168.1.0/24"));
        QCOMPARE(page.targetEdit()->accessibleName(),
                 QStringLiteral("Taranacak IPv4 CIDR aralığı"));
        QCOMPARE(page.timeoutSpinBox()->minimum(), NetworkScanner::MinimumTimeoutMs);
        QCOMPARE(page.timeoutSpinBox()->maximum(), NetworkScanner::MaximumTimeoutMs);
        QCOMPARE(page.timeoutSpinBox()->value(), 1000);
        QCOMPARE(page.timeoutSpinBox()->suffix(), QStringLiteral(" ms"));
        QCOMPARE(page.concurrency(), 32);
        QVERIFY(page.resolveHostnames());
        QVERIFY(page.readNeighborTable());
    }

    void emitsExplicitUserActions()
    {
        ScannerPage page;
        QSignalSpy useAdapter(&page, &ScannerPage::useAdapterRequested);
        QSignalSpy scan(&page, &ScannerPage::scanRequested);
        QVERIFY(useAdapter.isValid());
        QVERIFY(scan.isValid());

        auto *useAdapterButton = page.findChild<QPushButton *>(
            QStringLiteral("UseAdapterButton"));
        auto *scanButton = page.findChild<QPushButton *>(QStringLiteral("Primary"));
        QVERIFY(useAdapterButton);
        QVERIFY(scanButton);
        useAdapterButton->click();
        scanButton->click();
        QCOMPARE(useAdapter.count(), 1);
        QCOMPARE(scan.count(), 1);
    }
};

QTEST_MAIN(ScannerPageTests)
#include "test_scanner_page.moc"
