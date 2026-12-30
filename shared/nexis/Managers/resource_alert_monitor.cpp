#include "resource_alert_monitor.h"

#include <Managers/data_refresh_service.h>
#include <Managers/info_manager.h>
#include <Managers/setting_manager.h>
#include <Info/memory_info.h>

ResourceAlertMonitor::ResourceAlertMonitor(QObject *parent, DataRefreshService *refresh,
                                           InfoManager *infoManager, SettingManager *settings)
    : QObject(parent),
      mRefresh(refresh ? refresh : DataRefreshService::ins()),
      im(infoManager ? infoManager : InfoManager::ins()),
      mSettings(settings ? settings : SettingManager::ins())
{
    mClock.start();

    connect(mRefresh, &DataRefreshService::cpuUpdated, this,
            [this](const QList<int> &percents, double, const QList<double> &) { onCpuUpdated(percents); });
    connect(mRefresh, &DataRefreshService::memoryUpdated, this, &ResourceAlertMonitor::onMemoryUpdated);
    connect(mRefresh, &DataRefreshService::tempUpdated, this, &ResourceAlertMonitor::onTempUpdated);

    reloadSettings();
}

SustainedThresholdTracker::Config ResourceAlertMonitor::trackerConfig(Metric metric, int threshold,
                                                                      int durationSecs)
{
    SustainedThresholdTracker::Config config;
    config.threshold = threshold;
    config.durationMs = qint64(durationSecs) * 1000;
    config.cooldownMs = kCooldownMs;
    // Temperature ticks every 30 s when unfocused or hidden, so the default gap
    // limit would restart the episode on ordinary timer jitter.
    if (metric == Temp)
        config.maxGapMs = 90000;
    return config;
}

void ResourceAlertMonitor::reloadSettings()
{
    mThresholds[Cpu] = mSettings->getCpuAlertPercent();
    mDurationsSecs[Cpu] = mSettings->getCpuAlertSeconds();
    mThresholds[Memory] = mSettings->getMemoryAlertPercent();
    mDurationsSecs[Memory] = mSettings->getMemoryAlertSeconds();
    mThresholds[Temp] = im->hasThermalSensors() ? mSettings->getTempAlertCelsius() : 0;
    mDurationsSecs[Temp] = mSettings->getTempAlertSeconds();

    for (int m = 0; m < MetricCount; ++m) {
        mTrackers[m].setConfig(trackerConfig(Metric(m), mThresholds[m], mDurationsSecs[m]));
        applySubscription(Metric(m), mThresholds[m] > 0);
    }

    const bool wantDisk = mSettings->getDiskAlertPercent() > 0;
    if (wantDisk != mDiskSubscribed) {
        mDiskSubscribed = wantDisk;
        if (wantDisk)
            mRefresh->subscribe(DataRefreshService::Signal::DiskUsage, true);
        else
            mRefresh->unsubscribe(DataRefreshService::Signal::DiskUsage, true);
    }
}

void ResourceAlertMonitor::applySubscription(Metric metric, bool wanted)
{
    if (mSubscribed[metric] == wanted)
        return;
    mSubscribed[metric] = wanted;

    static const DataRefreshService::Signal kSignals[MetricCount] = {
        DataRefreshService::Signal::Cpu,
        DataRefreshService::Signal::Memory,
        DataRefreshService::Signal::Temp,
    };
    if (wanted)
        mRefresh->subscribe(kSignals[metric], true);
    else
        mRefresh->unsubscribe(kSignals[metric], true);
}

void ResourceAlertMonitor::onCpuUpdated(const QList<int> &percents)
{
    if (percents.isEmpty())
        return;
    evaluate(Cpu, percents.at(0));
}

void ResourceAlertMonitor::onMemoryUpdated(const MemorySnapshot &snap)
{
    if (snap.total == 0)
        return;
    evaluate(Memory, 100.0 * double(snap.used) / double(snap.total));
}

void ResourceAlertMonitor::onTempUpdated()
{
    // SSO-29041: hottest of the sensors the user has not hidden or excluded
    // (and that the junk heuristics did not flag), so a floating input can't
    // trip the alert.
    const ThermalSummary summary = im->getThermalSummary();
    if (summary.isValid())
        evaluate(Temp, summary.max);
}

void ResourceAlertMonitor::evaluate(Metric metric, double value)
{
    if (mThresholds[metric] <= 0)
        return;
    if (!mTrackers[metric].update(value, mClock.elapsed()))
        return;

    const int threshold = mThresholds[metric];
    const int secs = mDurationsSecs[metric];
    QString title;
    QString message;
    switch (metric) {
    case Cpu:
        title = tr("High CPU Usage");
        message = secs > 0 ? tr("CPU usage has stayed over %1% for %2 seconds.").arg(threshold).arg(secs)
                           : tr("The amount of CPU used is over %1%.").arg(threshold);
        break;
    case Memory:
        title = tr("High Memory Usage");
        message = secs > 0 ? tr("Memory usage has stayed over %1% for %2 seconds.").arg(threshold).arg(secs)
                           : tr("The amount of memory used is over %1%.").arg(threshold);
        break;
    case Temp:
        title = tr("High Temperature");
        message = secs > 0 ? tr("A sensor has stayed over %1 °C for %2 seconds.").arg(threshold).arg(secs)
                           : tr("A sensor is over %1 °C.").arg(threshold);
        break;
    default:
        return;
    }
    emit alertTriggered(title, message);
}
