#include "status_footer.h"

#include <QLabel>
#include <QProgressBar>
#include <QtTest>

class StatusFooterTests final : public QObject
{
    Q_OBJECT

private slots:
    void startsInReadyStateWithHiddenProgress()
    {
        StatusFooter footer;
        QVERIFY(footer.statusLabel());
        QVERIFY(footer.progressBar());
        QCOMPARE(footer.statusLabel()->objectName(), QStringLiteral("StatusFooter"));
        QCOMPARE(footer.statusLabel()->accessibleName(), QStringLiteral("Tarama durumu"));
        QVERIFY(footer.statusLabel()->text().contains(QStringLiteral("Hazır")));
        QVERIFY(footer.progressBar()->isHidden());
        QCOMPARE(footer.progressBar()->minimum(), 0);
        QCOMPARE(footer.progressBar()->maximum(), 1);
        QCOMPARE(footer.progressBar()->value(), 0);
    }

    void exposesMutableRuntimeStatusControls()
    {
        StatusFooter footer;
        footer.statusLabel()->setText(QStringLiteral("Tarama sürüyor"));
        footer.progressBar()->setRange(0, 10);
        footer.progressBar()->setValue(4);
        footer.progressBar()->show();

        QCOMPARE(footer.statusLabel()->text(), QStringLiteral("Tarama sürüyor"));
        QCOMPARE(footer.progressBar()->value(), 4);
        QVERIFY(!footer.progressBar()->isHidden());
    }
};

QTEST_MAIN(StatusFooterTests)
#include "test_status_footer.moc"
