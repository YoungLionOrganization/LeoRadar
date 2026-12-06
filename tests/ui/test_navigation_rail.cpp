#include "navigation_rail.h"
#include "../../src/ui/widgets/younglion_icons.h"

#include <QListWidget>
#include <QSignalSpy>
#include <QtTest>

class NavigationRailTests final : public QObject
{
    Q_OBJECT

private slots:
    void rendersVendoredIcons()
    {
        const auto icon = youngLionIcon("network/live");
        QVERIFY(!icon.isNull());
        QVERIFY(!icon.pixmap(24, 24).isNull());
        QVERIFY(youngLionIcon("missing").isNull());
    }

    void exposesAllApplicationSections()
    {
        NavigationRail rail;
        const auto *navigation = rail.findChild<QListWidget *>("Navigation");
        QVERIFY(navigation);
        QCOMPARE(navigation->count(), 7);
        QCOMPARE(rail.currentPage(), 0);
        QCOMPARE(navigation->item(0)->text(), QStringLiteral("Genel Bakış"));
        QCOMPARE(navigation->item(3)->text(), QStringLiteral("Tarayıcı"));
        QCOMPARE(navigation->item(6)->text(), QStringLiteral("Canlı İzleme" ));
    }

    void emitsPageSelectionAndIgnoresInvalidIndexes()
    {
        NavigationRail rail;
        QSignalSpy pageSelected(&rail, &NavigationRail::pageSelected);
        QVERIFY(pageSelected.isValid());

        rail.setCurrentPage(3);
        QCOMPARE(rail.currentPage(), 3);
        QCOMPARE(pageSelected.count(), 1);
        QCOMPARE(pageSelected.takeFirst().at(0).toInt(), 3);

        rail.setCurrentPage(-1);
        rail.setCurrentPage(99);
        QCOMPARE(rail.currentPage(), 3);
        QCOMPARE(pageSelected.count(), 0);
    }
};

QTEST_MAIN(NavigationRailTests)
#include "test_navigation_rail.moc"
