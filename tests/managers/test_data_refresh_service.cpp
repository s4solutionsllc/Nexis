#include <QTest>
#include <QDir>
#include <QList>
#include <QSignalSpy>
#include <QStandardPaths>

#include <Info/memory_info.h>

#include "Managers/data_refresh_service.h"
#include "Managers/resource_alert_monitor.h"
#include "Managers/resource_history_service.h"
#include "Managers/setting_manager.h"
#include "Managers/tray_health_monitor.h"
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

    void initTestCase();
    void cleanup();
    void hidingAppPausesWithoutMiniMonitor();
    void miniMonitorKeepsValuesLiveWhileAppHidden();
    void showingMiniMonitorResumesHiddenApp();
    void miniMonitorPreventsUnfocusedDownshift();

    void hiddenWithoutBackgroundSubscriptionStopsEveryTimer();
    void hiddenCpuWarningSamplesOnlyCpu();
    void hiddenTrayScoreFollowsReadings();
    void hiddenCpuAndMemoryWarningsFire();
    void temperatureWarningSurvivesTimerJitter();
    void backgroundSubscriptionsStartAndStopTimers();
    void historyRecordsWhileHidden();
    void diskThresholdHoldsDiskUsageSubscription();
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

static int activeTimers()
{
    int active = 0;
    const auto timers = DataRefreshService::ins()->findChildren<QTimer *>(Qt::FindDirectChildrenOnly);
    for (const QTimer *timer : timers)
        active += timer->isActive() ? 1 : 0;
    return active;
}

static void tick(const char *slot)
{
    QVERIFY(QMetaObject::invokeMethod(DataRefreshService::ins(), slot, Qt::DirectConnection));
}

static void setAlertThresholds(int cpu, int memory, int disk)
{
    SettingManager *sm = SettingManager::ins();
    sm->setCpuAlertPercent(cpu);
    sm->setMemoryAlertPercent(memory);
    sm->setDiskAlertPercent(disk);
    sm->setTempAlertCelsius(0);
    sm->setCpuAlertSeconds(0);
    sm->setMemoryAlertSeconds(0);
}

void TestDataRefreshService::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QDir().mkpath(SettingManager::ins()->getConfigPath());
    setAlertThresholds(0, 0, 0);
}

void TestDataRefreshService::cleanup()
{
    setAlertThresholds(0, 0, 0);
    setAppVisible(true);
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
    svc->start();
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

// SSO-30423
void TestDataRefreshService::hiddenWithoutBackgroundSubscriptionStopsEveryTimer()
{
    DataRefreshService *svc = DataRefreshService::ins();
    svc->start();
    svc->subscribe(DataRefreshService::Signal::Cpu);

    setAppVisible(false);
    QCOMPARE(activeTimers(), 0);
    QVERIFY(!svc->hasSubscribers(DataRefreshService::Signal::Cpu));

    svc->unsubscribe(DataRefreshService::Signal::Cpu);
}

void TestDataRefreshService::hiddenCpuWarningSamplesOnlyCpu()
{
    DataRefreshService *svc = DataRefreshService::ins();
    const QList<DataRefreshService::Signal> page = {
        DataRefreshService::Signal::Cpu, DataRefreshService::Signal::Memory,
        DataRefreshService::Signal::Gpu, DataRefreshService::Signal::Network,
        DataRefreshService::Signal::DiskUsage};
    svc->start();
    for (auto signal : page)
        svc->subscribe(signal);
    setAlertThresholds(99, 0, 0);
    ResourceAlertMonitor alerts;
    QTest::qWait(500); // let start()'s disk collection finish

    setAppVisible(false);
    QSignalSpy cpu(svc, &DataRefreshService::cpuUpdated);
    QSignalSpy memory(svc, &DataRefreshService::memoryUpdated);
    QSignalSpy gpu(svc, &DataRefreshService::gpuUpdated);
    QSignalSpy network(svc, &DataRefreshService::networkUpdated);
    QSignalSpy disk(svc, &DataRefreshService::diskUsageUpdated);
    tick("onFastTick");
    tick("onMediumTick");
    QTest::qWait(500);

    QCOMPARE(activeTimers(), 2);
    QCOMPARE(cpu.count(), 1);
    QCOMPARE(memory.count(), 0);
    QCOMPARE(gpu.count(), 0);
    QCOMPARE(network.count(), 0);
    QCOMPARE(disk.count(), 0);

    setAlertThresholds(0, 0, 0);
    alerts.reloadSettings();
    for (auto signal : page)
        svc->unsubscribe(signal);
}

void TestDataRefreshService::hiddenTrayScoreFollowsReadings()
{
    DataRefreshService *svc = DataRefreshService::ins();
    svc->start();
    TrayHealthMonitor tray;
    QSignalSpy text(&tray, &TrayHealthMonitor::scoreTextChanged);
    tray.setEnabled(true);
    QCOMPARE(text.count(), 1);

    setAppVisible(false);
    QCOMPARE(activeTimers(), 2);
    MemorySnapshot mem;
    mem.total = 100;
    mem.used = 10;
    mem.available = 90;
    emit svc->memoryUpdated(mem);
    text.clear();

    mem.used = 99;
    mem.available = 1;
    emit svc->memoryUpdated(mem);
    QCOMPARE(text.count(), 1);
    emit svc->memoryUpdated(mem);
    QCOMPARE(text.count(), 1);

    tray.setEnabled(false);
    QCOMPARE(activeTimers(), 0);
    tray.setEnabled(true);
    QCOMPARE(text.count(), 2);
}

void TestDataRefreshService::hiddenCpuAndMemoryWarningsFire()
{
    DataRefreshService *svc = DataRefreshService::ins();
    svc->start();
    setAlertThresholds(50, 0, 0);
    ResourceAlertMonitor alerts;
    QSignalSpy fired(&alerts, &ResourceAlertMonitor::alertTriggered);

    setAppVisible(false);
    QVERIFY(svc->hasSubscribers(DataRefreshService::Signal::Cpu));
    emit svc->cpuUpdated({90}, 1.0, {});
    emit svc->cpuUpdated({90}, 1.0, {});
    QCOMPARE(fired.count(), 1);

    // Any real machine uses more than 1% of its memory.
    setAlertThresholds(0, 1, 0);
    alerts.reloadSettings();
    fired.clear();
    tick("onFastTick");
    tick("onFastTick");
    QCOMPARE(fired.count(), 1);

    setAlertThresholds(0, 0, 0);
    alerts.reloadSettings();
}

void TestDataRefreshService::temperatureWarningSurvivesTimerJitter()
{
    const auto firedAtMs = [](SustainedThresholdTracker::Config config) -> qint64 {
        SustainedThresholdTracker tracker(config);
        qint64 now = 0;
        for (int i = 0; now <= 90000; ++i) {
            if (tracker.update(95.0, now))
                return now;
            now += (i % 2 == 0) ? 31500 : 28500; // 30 s +/- 5%
        }
        return -1;
    };

    auto config = ResourceAlertMonitor::trackerConfig(ResourceAlertMonitor::Temp, 80, 30);
    QVERIFY(firedAtMs(config) >= 0);
    config.maxGapMs = 30000;
    QCOMPARE(firedAtMs(config), qint64(-1));

    QCOMPARE(ResourceAlertMonitor::trackerConfig(ResourceAlertMonitor::Cpu, 80, 30).maxGapMs,
             qint64(30000));
}

void TestDataRefreshService::backgroundSubscriptionsStartAndStopTimers()
{
    DataRefreshService *svc = DataRefreshService::ins();
    svc->start();
    setAppVisible(false);
    QCOMPARE(activeTimers(), 0);

    svc->subscribe(DataRefreshService::Signal::Cpu, true);
    svc->subscribe(DataRefreshService::Signal::Temp, true);
    QCOMPARE(activeTimers(), 2);
    svc->unsubscribe(DataRefreshService::Signal::Cpu, true);
    QCOMPARE(activeTimers(), 2);
    svc->unsubscribe(DataRefreshService::Signal::Temp, true);
    QCOMPARE(activeTimers(), 0);

    svc->subscribe(DataRefreshService::Signal::Cpu, true);
    svc->subscribe(DataRefreshService::Signal::Memory, true);
    svc->stop();
    svc->unsubscribe(DataRefreshService::Signal::Cpu, true);
    QCOMPARE(activeTimers(), 0);
    setAppVisible(true);
    svc->addLiveSurface();
    svc->removeLiveSurface();
    svc->unsubscribe(DataRefreshService::Signal::Memory, true);
    QCOMPARE(activeTimers(), 0);
}

void TestDataRefreshService::historyRecordsWhileHidden()
{
    DataRefreshService *svc = DataRefreshService::ins();
    ResourceHistoryService *history = ResourceHistoryService::ins();
    svc->start();
    history->setEnabled(true);
    history->clearAll();

    setAppVisible(false);
    QCOMPARE(activeTimers(), 2);
    tick("onFastTick");
    QVERIFY(QMetaObject::invokeMethod(history, "onHistoryTick", Qt::DirectConnection));
    QVERIFY(QMetaObject::invokeMethod(history, "onFlushTick", Qt::DirectConnection));

    const auto rows = history->queryRaw(0, std::numeric_limits<qint32>::max());
    QCOMPARE(rows.size(), 1);
    QCOMPARE(rows.first().source, ResourceHistoryStore::SampleSource::LiveAggregated);
    QVERIFY(rows.first().cpuPct.has_value());
    QVERIFY(rows.first().memUsedBytes.has_value());

    history->setEnabled(false);
    QCOMPARE(activeTimers(), 0);
}

void TestDataRefreshService::diskThresholdHoldsDiskUsageSubscription()
{
    DataRefreshService *svc = DataRefreshService::ins();
    svc->start();
    ResourceAlertMonitor alerts;
    setAppVisible(false);
    QVERIFY(!svc->hasSubscribers(DataRefreshService::Signal::DiskUsage));

    setAlertThresholds(0, 0, 80);
    alerts.reloadSettings();
    QVERIFY(svc->hasSubscribers(DataRefreshService::Signal::DiskUsage));
    QCOMPARE(activeTimers(), 2);

    setAlertThresholds(0, 0, 0);
    alerts.reloadSettings();
    QVERIFY(!svc->hasSubscribers(DataRefreshService::Signal::DiskUsage));
    QCOMPARE(activeTimers(), 0);
    svc->stop();
}

QTEST_MAIN(TestDataRefreshService)
#include "test_data_refresh_service.moc"
