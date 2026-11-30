#include "metric_card.h"
#include "placeholder_page.h"

#include <QLabel>
#include <memory>
#include <QWidget>
#include <QtTest>

class UiComponentTests final : public QObject
{
    Q_OBJECT

private slots:
    void metricCardExposesItsValueLabel()
    {
        MetricCard card(QStringLiteral("DEVICES"), QStringLiteral("Detected devices"));
        QCOMPARE(card.objectName(), QStringLiteral("Card"));

        const auto *value = card.valueLabel();
        QVERIFY(value);
        QCOMPARE(value->objectName(), QStringLiteral("MetricValue"));
        QCOMPARE(value->text(), QStringLiteral("—"));

        const auto *title = card.findChild<QLabel *>(QStringLiteral("MetricTitle"));
        QVERIFY(title);
        QCOMPARE(title->text(), QStringLiteral("DEVICES"));
    }

    void placeholderPagePresentsExplicitDevelopmentState()
    {
        std::unique_ptr<QWidget> page(createPlaceholderPage(
            QStringLiteral("History"), QStringLiteral("History is not available yet.")));
        QVERIFY(page);

        const auto *title = page->findChild<QLabel *>(QStringLiteral("PageTitle"));
        const auto *state = page->findChild<QLabel *>(QStringLiteral("ComingSoonTitle"));
        const auto *description = page->findChild<QLabel *>(
            QStringLiteral("ComingSoonDescription"));
        QVERIFY(title);
        QVERIFY(state);
        QVERIFY(description);
        QCOMPARE(title->text(), QStringLiteral("History"));
        QCOMPARE(state->text(), QStringLiteral("Bu bölüm geliştirme aşamasında"));
        QCOMPARE(description->text(), QStringLiteral("History is not available yet."));
        QVERIFY(description->wordWrap());
    }
};

QTEST_MAIN(UiComponentTests)
#include "test_ui_components.moc"
