#include "workspace_page.h"
#include "../../src/ui/widgets/topology_visual_options.h"
#include "../../src/ui/widgets/motion.h"
#include "../../src/ui/language_manager.h"
#include <QSettings>
#include <QTemporaryDir>
#include "live_topology_view.h"

#include <QAbstractItemModel>
#include <QCheckBox>
#include <QComboBox>
#include <QTableView>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QSpinBox>
#include <QtTest>

class WorkspacePageTests final : public QObject
{
    Q_OBJECT

private slots:
    void retranslatesActiveSessionWithoutResettingState()
    {
        QTemporaryDir settings;
        QVERIFY(settings.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
        LanguageManager manager;
        WorkspacePage page;
        page.setIntervalSeconds(12);
        page.setSessionState(WorkspacePage::SessionDisplayState::Waiting, true, false,
                             QStringLiteral("192.168.1.0/24"), 4, 7, {});
        for (const auto &locale : {"en", "az", "de", "ru", "tr"}) {
            QVERIFY(manager.applyPreference(QString::fromLatin1(locale)));
            page.retranslate();
            const auto expected = QCoreApplication::translate("LeoRadar", "Sonraki tarama %1 s").arg(4);
            QCOMPARE(page.findChild<QLabel *>("WorkspaceStatus")->text(), expected);
            QCOMPARE(page.findChild<QLabel *>("WorkspaceCompletedCycles")->text(),
                     QCoreApplication::translate("LeoRadar", "%1 tur").arg(7));
            QCOMPARE(page.findChild<QSpinBox *>("WorkspaceInterval")->suffix(),
                     QCoreApplication::translate("LeoRadar", " s"));
            QCOMPARE(page.intervalSeconds(),12);
            QVERIFY(!page.findChild<QSpinBox *>("WorkspaceInterval")->isEnabled());
            QCOMPARE(page.findChild<LiveTopologyView *>()->accessibleName(),
                     QCoreApplication::translate("LeoRadar", "Canlı ağ topolojisi"));
        }
        qApp->removeTranslator(&manager);
    }

    void fitsTranslatedControlsAtCompactWidth()
    {
        WorkspacePage page;
        LanguageManager manager;
        QVERIFY(manager.applyPreference("de"));
        page.retranslate();
        page.resize(660, 620);
        page.show();
        QCoreApplication::processEvents();
        auto *button = page.findChild<QPushButton *>("Primary");
        auto *selector = page.findChild<QComboBox *>("WorkspaceViewSwitcher");
        auto *summary = page.findChild<QLabel *>("WorkspaceTopologySummary");
        QVERIFY(button->width() >= button->sizeHint().width());
        QVERIFY(selector->width() >= selector->minimumSizeHint().width());
        QVERIFY(summary->wordWrap());
        QVERIFY(page.findChild<QLabel *>("WorkspaceCompletedCycles")->isVisible());
        QVERIFY(page.findChild<QLabel *>("WorkspaceLastCompleted")->isVisible());
        page.setSessionState(WorkspacePage::SessionDisplayState::Stopping, true, false, {}, 0, 3, {});
        QVERIFY(!button->isEnabled());
        QVERIFY(manager.applyPreference("tr"));
        page.retranslate();
        qApp->removeTranslator(&manager);
    }

    void displaysRealScanProgressAndResetsNextRound()
    {
        WorkspacePage page;
        page.setSessionState(WorkspacePage::SessionDisplayState::Starting,true,false,{},0,0,{});
        auto *strip=page.findChild<QWidget *>("WorkspaceProgressStrip");
        QVERIFY(strip);
        auto *progress=static_cast<Motion::ProgressStrip *>(strip);
        QVERIFY(progress->indeterminate());
        page.setSessionState(WorkspacePage::SessionDisplayState::Scanning,true,false,{},0,0,{});
        page.setScanProgress(25,100);
        QCOMPARE(progress->targetFraction(),0.25);
        QVERIFY(!progress->indeterminate());
        QVERIFY(page.findChild<QLabel *>("WorkspaceStatus")->text().contains("25/100"));
        page.setSessionState(WorkspacePage::SessionDisplayState::Waiting,true,false,{},2,1,{});
        QVERIFY(!progress->indeterminate());
        page.setSessionState(WorkspacePage::SessionDisplayState::Starting,true,false,{},0,1,{});
        QVERIFY(progress->indeterminate());
        QCOMPARE(progress->targetFraction(),0.0);
    }

    void normalizesTopologyVisualOptions()
    {
        TopologyVisualOptions options;
        options.style=TopologyStyle(99); options.speed=500; options.intensity=-1; options.fps=23;
        options.normalize();
        QCOMPARE(int(options.style),int(TopologyStyle::Classic));
        QCOMPARE(options.speed,200);
        QCOMPARE(options.intensity,0);
        QCOMPARE(options.fps,0);
        // Zero selects automatic pacing. Manual limits include both endpoints.
        for (int value : {0, 24, 30, 60, 144, 200, 240}) {
            options.fps=value;
            options.normalize();
            QCOMPARE(options.fps,value);
        }
        for (int value : {-1, 1, 23, 241, 1000}) {
            options.fps=value;
            options.normalize();
            QCOMPARE(options.fps,0);
        }
        WorkspacePage page;
        QVERIFY(page.findChild<QPushButton *>("WorkspaceVisualization"));
    }

    void exposesSessionConfiguration()
    {
        WorkspacePage page;
        auto *interval = page.findChild<QSpinBox *>(QStringLiteral("WorkspaceInterval"));
        auto *history = page.findChild<QCheckBox *>(QStringLiteral("WorkspaceRecordHistory"));
        QVERIFY(interval);
        QVERIFY(history);
        QCOMPARE(interval->minimum(), 1);
        QCOMPARE(interval->maximum(), 300);
        QCOMPARE(page.intervalSeconds(), 5);
        QVERIFY(page.recordHistory());

        interval->setValue(12);
        history->setChecked(false);
        QCOMPARE(page.intervalSeconds(), 12);
        QVERIFY(!page.recordHistory());
    }

    void emitsStartAndStopRequests()
    {
        WorkspacePage page;
        QSignalSpy startRequested(&page, &WorkspacePage::startRequested);
        QSignalSpy stopRequested(&page, &WorkspacePage::stopRequested);
        QVERIFY(startRequested.isValid());
        QVERIFY(stopRequested.isValid());

        auto *toggle = page.findChild<QPushButton *>(QStringLiteral("Primary"));
        QVERIFY(toggle);
        QVERIFY(!toggle->isEnabled());
        page.setStartEnabled(true);
        QVERIFY(toggle->isEnabled());
        toggle->click();
        QCOMPARE(startRequested.count(), 1);

        page.setSessionState(WorkspacePage::SessionDisplayState::Scanning, true, false,
                             QStringLiteral("192.168.1.0/24"), 0, 0, {});
        toggle->click();
        QCOMPARE(stopRequested.count(), 1);
        QVERIFY(!page.findChild<QSpinBox *>(QStringLiteral("WorkspaceInterval"))->isEnabled());
    }

    void displaysSelectedDeviceInspector()
    {
        WorkspacePage page;
        Device device;
        device.address = QHostAddress(QStringLiteral("192.168.1.42"));
        device.hostname = QStringLiteral("workstation");
        device.vendor = QStringLiteral("Example Vendor");
        device.macAddress = QStringLiteral("AA:BB:CC:DD:EE:FF");
        device.reachability = DeviceReachability::Reachable;

        page.setSelectedDeviceDetails(&device);
        auto *details = page.findChild<QLabel *>(QStringLiteral("WorkspaceDeviceDetails"));
        QVERIFY(details);
        QVERIFY(details->text().contains(QStringLiteral("192.168.1.42")));
        QVERIFY(details->text().contains(QStringLiteral("workstation")));
        QVERIFY(details->text().contains(QStringLiteral("AA:BB:CC:DD:EE:FF")));

        page.setSelectedDeviceDetails(nullptr);
        QVERIFY(details->text().contains(QStringLiteral("topolojiden")));
    }

    void exposesLiveTopologyWidget()
    {
        WorkspacePage page;
        auto *topology = page.findChild<LiveTopologyView *>(QStringLiteral("LiveTopologyView"));
        QVERIFY(topology);
        QVERIFY(page.findChild<QCheckBox *>(QStringLiteral("WorkspaceShowUnverified")));
        QVERIFY(page.findChild<QCheckBox *>(QStringLiteral("WorkspaceAnimateConnections")));
    }

    void switchesBetweenViewsAndKeepsSelection()
    {
        WorkspacePage page;
        Device first;
        first.address = QHostAddress(QStringLiteral("192.168.70.10"));
        first.hostname = QStringLiteral("first-host");
        first.reachability = DeviceReachability::Reachable;
        Device second;
        second.address = QHostAddress(QStringLiteral("192.168.70.11"));
        second.reachability = DeviceReachability::Unknown;
        Device outside;
        outside.address = QHostAddress(QStringLiteral("192.168.71.99"));
        outside.reachability = DeviceReachability::Reachable;
        page.setTopologySnapshot({first, second, outside}, QHostAddress(QStringLiteral("192.168.70.0")),
                                 24, 0, {}, true);

        auto *switcher = page.findChild<QComboBox *>(QStringLiteral("WorkspaceViewSwitcher"));
        auto *table = page.findChild<QTableView *>(QStringLiteral("WorkspaceDeviceTable"));
        QVERIFY(switcher);
        QVERIFY(table);
        QCOMPARE(switcher->count(), 2);
        QCOMPARE(page.activeViewIndex(), 0);
        QCOMPARE(table->model()->rowCount(), 2);

        page.setSessionState(WorkspacePage::SessionDisplayState::Waiting, true, false,
                             QStringLiteral("192.168.70.0/24"), 9, 3,
                             QDateTime::fromString(QStringLiteral("2026-12-05T14:00:00Z"), Qt::ISODate));
        QSignalSpy selected(&page, &WorkspacePage::deviceSelected);
        QSignalSpy startRequested(&page, &WorkspacePage::startRequested);
        QSignalSpy stopRequested(&page, &WorkspacePage::stopRequested);
        QVERIFY(selected.isValid());
        const auto startStatus = page.findChild<QLabel *>(QStringLiteral("WorkspaceStatus"))->text();
        const auto startCycles = page.findChild<QLabel *>(QStringLiteral("WorkspaceCompletedCycles"))->text();
        switcher->setCurrentIndex(1);
        QCOMPARE(page.activeViewIndex(), 1);
        QCOMPARE(page.findChild<QLabel *>(QStringLiteral("WorkspaceStatus"))->text(), startStatus);
        QCOMPARE(page.findChild<QLabel *>(QStringLiteral("WorkspaceCompletedCycles"))->text(), startCycles);
        QCOMPARE(startRequested.count(), 0);
        QCOMPARE(stopRequested.count(), 0);
        table->setCurrentIndex(table->model()->index(0, 0));
        const QString selectedIp = table->currentIndex().data(Qt::UserRole).toString();
        QVERIFY(!selectedIp.isEmpty());
        QCOMPARE(page.selectedDevice(), selectedIp);
        QCOMPARE(selected.count(), 1);

        Device third;
        third.address = QHostAddress(QStringLiteral("192.168.70.12"));
        third.hostname = QStringLiteral("third-host");
        third.reachability = DeviceReachability::Reachable;
        Device updatedFirst = first;
        updatedFirst.hostname = QStringLiteral("updated-host");
        page.setTopologySnapshot({updatedFirst, second, third, outside},
                                 QHostAddress(QStringLiteral("192.168.70.0")), 24, 0, {}, true);
        QCOMPARE(table->model()->rowCount(), 3);
        QCOMPARE(page.selectedDevice(), selectedIp);
        QCOMPARE(table->currentIndex().data(Qt::UserRole).toString(), selectedIp);
        QCOMPARE(table->model()->index(0, 1).data().toString(),
                 QStringLiteral("updated-host"));
        QCOMPARE(selected.count(), 1);

        switcher->setCurrentIndex(0);
        QCOMPARE(page.activeViewIndex(), 0);
        QCOMPARE(page.selectedDevice(), selectedIp);
        QCOMPARE(selected.count(), 1);
        auto *topology = page.findChild<LiveTopologyView *>();
        QVERIFY(topology);
        topology->selectDevice(second.address.toString());
        QCOMPARE(page.selectedDevice(), second.address.toString());
        QCOMPARE(table->currentIndex().data(Qt::UserRole).toString(), second.address.toString());
        page.selectDevice(first.address.toString());
        QCOMPARE(page.selectedDevice(), first.address.toString());
        QCOMPARE(table->currentIndex().data(Qt::UserRole).toString(), first.address.toString());
        page.selectDevice(second.address.toString());
        QCOMPARE(page.selectedDevice(), second.address.toString());
        QCOMPARE(table->currentIndex().data(Qt::UserRole).toString(), second.address.toString());

        auto *showUnverified = page.findChild<QCheckBox *>(QStringLiteral("WorkspaceShowUnverified"));
        QVERIFY(showUnverified);
        showUnverified->setChecked(false);
        QCOMPARE(table->model()->rowCount(), 2);
        QVERIFY(page.selectedDevice().isEmpty());

        page.setTopologySnapshot({first, second, outside}, QHostAddress(), -1, 0, {}, false);
        QCOMPARE(table->model()->rowCount(), 0);
        QVERIFY(page.findChild<QLabel *>(QStringLiteral("WorkspaceDeviceListEmptyState"))->text()
                    .contains(QStringLiteral("kapsamda"), Qt::CaseInsensitive));
    }

    void updatesDeviceRowsIncrementally()
    {
        WorkspacePage page;
        const QHostAddress scope(QStringLiteral("192.168.90.0"));
        Device first;
        first.address = QHostAddress(QStringLiteral("192.168.90.10"));
        first.hostname = QStringLiteral("initial-host");
        first.reachability = DeviceReachability::Reachable;
        page.setTopologySnapshot({first}, scope, 24, 0, {}, true);

        auto *table = page.findChild<QTableView *>(QStringLiteral("WorkspaceDeviceTable"));
        QVERIFY(table);
        auto *model = table->model();
        QVERIFY(model);
        QSignalSpy resets(model, &QAbstractItemModel::modelReset);
        QSignalSpy changes(model, &QAbstractItemModel::dataChanged);
        QSignalSpy inserted(model, &QAbstractItemModel::rowsInserted);
        QSignalSpy removed(model, &QAbstractItemModel::rowsRemoved);
        QVERIFY(resets.isValid());
        QVERIFY(changes.isValid());
        QVERIFY(inserted.isValid());
        QVERIFY(removed.isValid());

        first.hostname = QStringLiteral("updated-host");
        page.setTopologySnapshot({first}, scope, 24, 0, {}, true);
        QCOMPARE(resets.count(), 0);
        QVERIFY(changes.count() > 0);
        QCOMPARE(model->index(0, 1).data().toString(), QStringLiteral("updated-host"));

        Device second;
        second.address = QHostAddress(QStringLiteral("192.168.90.11"));
        second.reachability = DeviceReachability::Unknown;
        page.setTopologySnapshot({first, second}, scope, 24, 0, {}, true);
        QVERIFY(inserted.count() > 0);
        QCOMPARE(model->rowCount(), 2);

        page.setTopologySnapshot({second}, scope, 24, 0, {}, true);
        QVERIFY(removed.count() > 0);
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->index(0, 0).data().toString(), second.address.toString());
        QCOMPARE(resets.count(), 0);
    }

    void keepsAdapterSelectionAvailableInLiveView()
    {
        WorkspacePage page;
        QSignalSpy changed(&page, &WorkspacePage::interfaceSelectionChanged);
        QVERIFY(changed.isValid());

        page.setNetworkInterfaces(
            {QStringLiteral("enp2s0 · 192.168.1.0/24"),
             QStringLiteral("wlan0 · 10.0.0.0/24")},
            {QStringLiteral("192.168.1.0/24"), QStringLiteral("10.0.0.0/24")}, 0);

        auto *selector = page.findChild<QComboBox *>(QStringLiteral("WorkspaceInterfaceSelector"));
        QVERIFY(selector);
        QCOMPARE(selector->count(), 2);
        QCOMPARE(selector->currentIndex(), 0);
        selector->setCurrentIndex(1);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.takeFirst().at(0).toInt(), 1);

        page.setSelectedInterfaceIndex(0);
        QCOMPARE(selector->currentIndex(), 0);
        QCOMPARE(changed.count(), 0);
    }

    void exposesFullscreenToggleWithoutChangingSession()
    {
        WorkspacePage page;
        page.setSessionState(WorkspacePage::SessionDisplayState::Waiting, true, false,
                             QStringLiteral("192.168.1.0/24"), 3, 4, {});
        QSignalSpy fullscreen(&page, &WorkspacePage::fullscreenToggled);
        QVERIFY(fullscreen.isValid());

        auto *button = page.findChild<QPushButton *>(QStringLiteral("WorkspaceFullscreen"));
        QVERIFY(button);
        button->click();
        QCOMPARE(fullscreen.count(), 1);
        QCOMPARE(fullscreen.takeFirst().at(0).toBool(), true);

        page.setFullscreenMode(true);
        QCOMPARE(button->text(), QStringLiteral("Pencere moduna dön"));
        QCOMPARE(page.findChild<QPushButton *>(QStringLiteral("Primary"))->text(),
                 QStringLiteral("Canlı izlemeyi durdur"));
        button->click();
        QCOMPARE(fullscreen.count(), 1);
        QCOMPARE(fullscreen.takeFirst().at(0).toBool(), false);
        page.setFullscreenMode(false);
        QCOMPARE(button->text(), QStringLiteral("Tam ekran"));
    }

    void updatesSessionSummary()
    {
        WorkspacePage page;
        const auto last = QDateTime::fromString(QStringLiteral("2026-12-05T14:32:00Z"), Qt::ISODate);
        page.setSessionState(WorkspacePage::SessionDisplayState::Waiting, true, false,
                             QStringLiteral("192.168.1.0/24"), 4, 7, last);

        QVERIFY(page.findChild<QLabel *>(QStringLiteral("WorkspaceStatus"))->text()
                    .contains(QStringLiteral("4 s")));
        QCOMPARE(page.findChild<QLabel *>(QStringLiteral("WorkspaceScope"))->text(),
                 QStringLiteral("192.168.1.0/24"));
        QCOMPARE(page.findChild<QLabel *>(QStringLiteral("WorkspaceCompletedCycles"))->text(),
                 QStringLiteral("7 tur"));
        QVERIFY(!page.findChild<QLabel *>(QStringLiteral("WorkspaceLastCompleted"))->text().isEmpty());
    }
};

QTEST_MAIN(WorkspacePageTests)
#include "test_workspace_page.moc"
