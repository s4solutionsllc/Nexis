#include "health_score_feed.h"

#include <Managers/data_refresh_service.h>
#include <Managers/info_manager.h>
#include <Info/battery_info.h>
#include <Info/disk_health_info.h>
#include <Info/disk_info.h>
#include <Info/memory_info.h>

namespace {
// SSO-29041: the hottest *included* sensor, never "sensor 0" (which may be a
// hidden or junk input). Matches the Dashboard tile and the checkup.
double hottestIncludedTempC(InfoManager *im)
{
    const ThermalSummary s = im->getThermalSummary();
    return s.isValid() ? s.max : 0.0;
}
}

HealthScoreFeed::HealthScoreFeed(QObject *parent, bool background)
    : QObject(parent), mBackground(background)
{
}

HealthScoreFeed::~HealthScoreFeed()
{
    setEnabled(false);
}

void HealthScoreFeed::setEnabled(bool enabled)
{
    if (mEnabled == enabled)
        return;
    mEnabled = enabled;

    DataRefreshService *svc = DataRefreshService::ins();

    if (!mEnabled) {
        disconnect(svc, nullptr, this, nullptr);
        svc->unsubscribe(DataRefreshService::Signal::Cpu, mBackground);
        svc->unsubscribe(DataRefreshService::Signal::Memory, mBackground);
        svc->unsubscribe(DataRefreshService::Signal::DiskUsage, mBackground);
        if (mHasTemp)
            svc->unsubscribe(DataRefreshService::Signal::Temp, mBackground);
        if (mHasBattery)
            svc->unsubscribe(DataRefreshService::Signal::Battery, mBackground);
        mHasTemp = mHasBattery = false;
        return;
    }

    InfoManager *im = InfoManager::ins();
    mHasTemp = im->hasThermalSensors();
    mHasBattery = im->hasBattery();

    // Every component present on this machine counts — same availability
    // rules as the Dashboard tile.
    mCalculator.setComponentAvailable("temp", mHasTemp);
    mCalculator.setComponentAvailable("battery", mHasBattery);
    mCalculator.setComponentAvailable("smart", im->hasDiskHealth());

    // Seed the components whose signals tick slowly so the first number
    // shown is not computed from defaults of 100.
    if (mHasTemp)
        mCalculator.applyTemp(hottestIncludedTempC(im));
    if (mHasBattery)
        mCalculator.applyBattery(im->getBatteryData());
    mCalculator.applyDrives(im->getDriveHealth());

    svc->subscribe(DataRefreshService::Signal::Cpu, mBackground);
    svc->subscribe(DataRefreshService::Signal::Memory, mBackground);
    svc->subscribe(DataRefreshService::Signal::DiskUsage, mBackground);
    connect(svc, &DataRefreshService::cpuUpdated, this, &HealthScoreFeed::onCpuUpdated);
    connect(svc, &DataRefreshService::memoryUpdated, this, &HealthScoreFeed::onMemoryUpdated);
    connect(svc, &DataRefreshService::diskUsageUpdated, this, &HealthScoreFeed::onDiskUsageUpdated);
    if (mHasTemp) {
        svc->subscribe(DataRefreshService::Signal::Temp, mBackground);
        connect(svc, &DataRefreshService::tempUpdated, this, &HealthScoreFeed::onTempUpdated);
    }
    if (mHasBattery) {
        svc->subscribe(DataRefreshService::Signal::Battery, mBackground);
        connect(svc, &DataRefreshService::batteryUpdated, this, &HealthScoreFeed::onBatteryUpdated);
    }
    // diskHealthUpdated has no subscriber gate — it rides the slow tick.
    connect(svc, &DataRefreshService::diskHealthUpdated, this, &HealthScoreFeed::onDiskHealthUpdated);

    emit changed();
}

void HealthScoreFeed::onCpuUpdated(const QList<int> &percents, double clockGHz,
                                   const QList<double> &loadAvgs)
{
    Q_UNUSED(percents)
    Q_UNUSED(clockGHz)
    const int coreCount = InfoManager::ins()->getCpuCoreCount();
    mCalculator.applyCpu(coreCount, loadAvgs.isEmpty() ? 0.0 : loadAvgs.first());
    emit changed();
}

void HealthScoreFeed::onMemoryUpdated(const MemorySnapshot &snap)
{
    mCalculator.applyMemory(snap);
    emit changed();
}

void HealthScoreFeed::onDiskUsageUpdated(const QList<Disk> &disks)
{
    mCalculator.applyDisks(disks);
    emit changed();
}

void HealthScoreFeed::onTempUpdated()
{
    mCalculator.applyTemp(hottestIncludedTempC(InfoManager::ins()));
    emit changed();
}

void HealthScoreFeed::onBatteryUpdated(const BatteryData &bat)
{
    mCalculator.applyBattery(bat);
    emit changed();
}

void HealthScoreFeed::onDiskHealthUpdated(const QList<DriveHealth> &drives)
{
    mCalculator.applyDrives(drives);
    emit changed();
}
