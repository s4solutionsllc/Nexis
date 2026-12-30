#include <QTest>
#include <QList>
#include <QSignalSpy>
#include <QStandardPaths>

#include "Managers/data_refresh_service.h"
#include "Pages/MiniMonitor/mini_monitor_window.h"
#include "signal_mapper.h"

// SSO-3380 / WI-18: cover the predicate that gates the cpuUpdated emit
// when the producer (host_processor_info on macOS, /proc/stat on Linux)
// returns an empty list on a transient read failure. Before this guard
// existed, DashboardPage::onCpuUpdated indexed percents.at(0) and
// ResourcesPage::onCpuUpdated indexed percents.at(j+1) — UB in release.
class TestDataRefreshService : public QObject
{
    Q_OBJECT

private slots:
    void cpuPayload_emptyListIsNotEmittable();
    void cpuPayload_singleOverallEntryIsEmittable();
    void cpuPayload_overallPlusPerCoreIsEmittable();

    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
    void hidingAppPausesWithoutMiniMonitor();
    void miniMonitorKeepsValuesLiveWhileAppHidden();
    void showingMiniMonitorResumesHiddenApp();
    void miniMonitorPreventsUnfocusedDownshift();
};

void TestDataRefreshService::cpuPayload_emptyListIsNotEmittable()
{
    QList<int> percents; // producer failure: host_processor_info / /proc/stat
    QVERIFY(!DataRefreshService::isCpuPayloadEmittable(percents));
}

void TestDataRefreshService::cpuPayload_singleOverallEntryIsEmittable()
{
    // Minimum viable payload: overall % only. DashboardPage reads .at(0);
    // ResourcesPage now bounds-checks before reading .at(j+1).
    QList<int> percents = {42};
    QVERIFY(DataRefreshService::isCpuPayloadEmittable(percents));
}

void TestDataRefreshService::cpuPayload_overallPlusPerCoreIsEmittable()
{
    QList<int> percents = {42, 30, 55, 12, 78};
    QVERIFY(DataRefreshService::isCpuPayloadEmittable(percents));
}

static void setAppVisible(bool visible)
{
    emit SignalMapper::ins()->sigAppVisibilityChanged(visible);
}

void TestDataRefreshService::hidingAppPausesWithoutMiniMonitor()
{
    DataRefreshService::ins(); // connects to SignalMapper on construction
    setAppVisible(false);
    QVERIFY(DataRefreshService::ins()->isPaused());
    setAppVisible(true);
    QVERIFY(!DataRefreshService::ins()->isPaused());
}

// SSO-30418
void TestDataRefreshService::miniMonitorKeepsValuesLiveWhileAppHidden()
{
    DataRefreshService *svc = DataRefreshService::ins();
    svc->start();
    MiniMonitorWindow monitor;
    monitor.show();

    setAppVisible(false);
    QVERIFY(!svc->isPaused());
    QSignalSpy cpu(svc, &DataRefreshService::cpuUpdated);
    QVERIFY(cpu.wait(3000));

    monitor.hide();
    QVERIFY(svc->isPaused());
    setAppVisible(true);
    svc->stop();
}

void TestDataRefreshService::showingMiniMonitorResumesHiddenApp()
{
    DataRefreshService *svc = DataRefreshService::ins();
    setAppVisible(false);
    QVERIFY(svc->isPaused());

    MiniMonitorWindow monitor;
    QSignalSpy cpu(svc, &DataRefreshService::cpuUpdated);
    monitor.show();
    QVERIFY(!svc->isPaused());
    QVERIFY(!cpu.isEmpty());

    monitor.hide();
    QVERIFY(svc->isPaused());
    setAppVisible(true);
    svc->stop();
}

void TestDataRefreshService::miniMonitorPreventsUnfocusedDownshift()
{
    DataRefreshService *svc = DataRefreshService::ins();
    emit SignalMapper::ins()->sigAppFocusChanged(false);
    QCOMPARE(svc->powerMode(), DataRefreshService::PowerMode::Unfocused);

    MiniMonitorWindow monitor;
    monitor.show();
    QCOMPARE(svc->powerMode(), DataRefreshService::PowerMode::Normal);
    monitor.hide();
    QCOMPARE(svc->powerMode(), DataRefreshService::PowerMode::Unfocused);
    emit SignalMapper::ins()->sigAppFocusChanged(true);
}

QTEST_MAIN(TestDataRefreshService)
#include "test_data_refresh_service.moc"
