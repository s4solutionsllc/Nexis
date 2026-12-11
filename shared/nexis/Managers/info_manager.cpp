#include "info_manager.h"
#include "Common/doc_capture_mode.h"
#include <QDateTime>
#include <QStandardPaths>
#include "Managers/setting_manager.h"
#include <QNetworkInterface>
#include <QHostAddress>

#ifdef Q_OS_MACOS
#include <Info/cpu_info_macos.h>
#include <Info/disk_info_macos.h>
#include <Info/memory_info_macos.h>
#include <Info/network_info_macos.h>
#include <Info/system_info_macos.h>
#include <Info/process_info_macos.h>
#include <Info/thermal_info_macos.h>
#include <Info/fan_info_macos.h>
#include <Info/gpu_info_macos.h>
#include <Info/battery_info_macos.h>
#include <Info/disk_health_info_macos.h>
#include <Info/update_info_macos.h>
#include <Info/power_profile_info_macos.h>
#include <Info/boot_analysis_info_macos.h>
#include <Info/startup_info_macos.h>
#else
#include <Info/cpu_info_linux.h>
#include <Info/disk_info_linux.h>
#include <Info/memory_info_linux.h>
#include <Info/network_info_linux.h>
#include <Info/system_info_linux.h>
#include <Info/process_info_linux.h>
#include <Info/thermal_info_linux.h>
#include <Info/fan_info_linux.h>
#include <Info/gpu_info_linux.h>
#include <Info/battery_info_linux.h>
#include <Info/disk_health_info_linux.h>
#include <Info/update_info_linux.h>
#include <Info/power_profile_info_linux.h>
#include <Info/boot_analysis_info_linux.h>
#include <Info/startup_info_linux.h>
#include <Info/psi_info.h>
#include <Info/oomd_info_linux.h>
#include <Info/rapl_power_info.h>
#endif

InfoManager *InfoManager::instance = nullptr;

InfoManager::InfoManager()
{
#ifdef Q_OS_MACOS
    ci  = std::make_unique<CpuInfoMacOS>();
    di  = std::make_unique<DiskInfoMacOS>();
    mi  = std::make_unique<MemoryInfoMacOS>();
    ni  = std::make_unique<NetworkInfoMacOS>();
    si  = std::make_unique<SystemInfoMacOS>();
    pi  = std::make_unique<ProcessInfoMacOS>();
    ti  = std::make_unique<ThermalInfoMacOS>();
    fi  = std::make_unique<FanInfoMacOS>();
    gi  = std::make_unique<GpuInfoMacOS>();
    bi  = std::make_unique<BatteryInfoMacOS>();
    dhi = std::make_unique<DiskHealthInfoMacOS>();
    upd = std::make_unique<UpdateInfoMacOS>();
    ppi = std::make_unique<PowerProfileInfoMacOS>();
    bai = std::make_unique<BootAnalysisInfoMacOS>();
    sui = std::make_unique<StartupInfoMacOS>();
#else
    ci  = std::make_unique<CpuInfoLinux>();
    di  = std::make_unique<DiskInfoLinux>();
    mi  = std::make_unique<MemoryInfoLinux>();
    ni  = std::make_unique<NetworkInfoLinux>();
    si  = std::make_unique<SystemInfoLinux>();
    pi  = std::make_unique<ProcessInfoLinux>();
    ti  = std::make_unique<ThermalInfoLinux>();
    fi  = std::make_unique<FanInfoLinux>();
    gi  = std::make_unique<GpuInfoLinux>();
    bi  = std::make_unique<BatteryInfoLinux>();
    dhi  = std::make_unique<DiskHealthInfoLinux>();
    upd  = std::make_unique<UpdateInfoLinux>();
    ppi  = std::make_unique<PowerProfileInfoLinux>();
    bai  = std::make_unique<BootAnalysisInfoLinux>();
    sui  = std::make_unique<StartupInfoLinux>();
    psii = std::make_unique<PsiInfo>();
    oomd = std::make_unique<OomdInfoLinux>();
    rapl = std::make_unique<RaplPowerInfo>();
#endif
}

InfoManager *InfoManager::ins()
{
    if(! instance){
        instance = new InfoManager;
    }

    return instance;
}

QString InfoManager::getUserName() const
{
    return si->getUsername();
}

QStringList InfoManager::getUserList() const
{
    return si->getUserList();
}

QStringList InfoManager::getGroupList() const
{
    return si->getGroupList();
}

/*
 * System / CPU descriptive strings — facade over SystemInfo / CpuInfo so
 * `shared/nexis/Pages` doesn't have to stack-construct platform subclasses.
 */
QString InfoManager::getHostname() const
{
    if (DocCaptureMode::isActive())
        return DocCaptureMode::placeholderHostname();
    return si->getHostname();
}

QString InfoManager::getPlatform() const
{
    return si->getPlatform();
}

QString InfoManager::getDistribution() const
{
    return si->getDistribution();
}

QString InfoManager::getKernel() const
{
    return si->getKernel();
}

QString InfoManager::getCpuModel() const
{
    return si->getCpuModel();
}

QString InfoManager::getCpuSpeed() const
{
    return si->getCpuSpeed();
}

QString InfoManager::getCpuCoreLabel() const
{
    return si->getCpuCore();
}

int InfoManager::getCpuPhysicalCoreCount() const
{
    return ci->getCpuPhysicalCoreCount();
}

/*
 * CPU Provider
 */
int InfoManager::getCpuCoreCount() const
{
    return ci->getCpuCoreCount();
}

QList<int> InfoManager::getCpuPercents() const
{
    return ci->getCpuPercents();
}

QList<double> InfoManager::getCpuLoadAvgs() const
{
    return ci->getLoadAvgs();
}

double InfoManager::getCpuClock() const
{
    return ci->getAvgClock();
}

QList<double> InfoManager::getCpuClocks() const
{
    return ci->getClocks();
}

/*
 * Memory Provider
 */
void InfoManager::updateMemoryInfo()
{
    mi->updateMemoryInfo();
}

quint64 InfoManager::getSwapUsed() const
{
    return mi->getSwapUsed();
}

quint64 InfoManager::getSwapTotal() const
{
    return mi->getSwapTotal();
}

quint64 InfoManager::getMemUsed() const
{
    return mi->getMemUsed();
}

quint64 InfoManager::getMemTotal() const
{
    return mi->getMemTotal();
}

quint64 InfoManager::getMemWired() const
{
    return mi->getMemWired();
}

quint64 InfoManager::getMemActive() const
{
    return mi->getMemActive();
}

quint64 InfoManager::getMemInactive() const
{
    return mi->getMemInactive();
}

quint64 InfoManager::getMemCompressed() const
{
    return mi->getMemCompressed();
}

quint64 InfoManager::getMemAvailable() const
{
    return mi->getMemAvailable();
}

quint64 InfoManager::getMemCached() const
{
    return mi->getMemCached();
}

int InfoManager::getMemPressureLevel() const
{
    return mi->getPressureLevel();
}

/*
 * Disk Provider
 */
QList<Disk> InfoManager::getDisks() const
{
    return di->getDisks();
}

void InfoManager::updateDiskInfo()
{
    di->updateDiskInfo();
}

QList<Disk> InfoManager::collectDiskInfo() const
{
    return di->collectDiskInfo();
}

void InfoManager::setDisks(QList<Disk> disks)
{
    di->setDisks(std::move(disks));
}

QList<quint64> InfoManager::getDiskIO()
{
    return di->getDiskIO();
}

QList<QString> InfoManager::getFileSystemTypes()
{
    return di->fileSystemTypes();
}

QList<QString> InfoManager::getDevices()
{
    return di->devices();
}

/********************
 * Network Provider
 *******************/
void InfoManager::updateNetworkBytes()
{
    ni->updateNetworkBytes();
}

quint64 InfoManager::getRXbytes() const
{
    return ni->getRXbytes();
}

quint64 InfoManager::getTXbytes() const
{
    return ni->getTXbytes();
}

QString InfoManager::getDefaultNetworkInterface() const
{
    return ni->getDefaultNetworkInterface();
}

QStringList InfoManager::getNetworkInterfaceNames() const
{
    // GH#191: the palette should only offer interfaces a user would actually
    // monitor. getInterfaceStats() keeps every up/running non-loopback iface,
    // which on macOS includes Apple-internal/virtual ones (awdl0, anpi*, llw0,
    // ap1, bridge0, idle utunN) that carry only a link-local address. Keep an
    // interface only if it is up + running + non-loopback AND has at least one
    // ROUTABLE address (not link-local, not loopback) — i.e. it is actually
    // carrying usable connectivity (Wi-Fi/Ethernet, or an active VPN tunnel).
    QStringList names;
    const NetInterfaceStatsMap stats = getInterfaceStats();
    for (auto it = stats.constBegin(); it != stats.constEnd(); ++it) {
        const QNetworkInterface iface = QNetworkInterface::interfaceFromName(it.key());
        if (!iface.isValid())
            continue;
        const QNetworkInterface::InterfaceFlags flags = iface.flags();
        if (!(flags & QNetworkInterface::IsUp) ||
            !(flags & QNetworkInterface::IsRunning) ||
            (flags & QNetworkInterface::IsLoopBack))
            continue;
        bool routable = false;
        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            const QHostAddress ip = entry.ip();
            if (!ip.isNull() && !ip.isLinkLocal() && !ip.isLoopback()) {
                routable = true;
                break;
            }
        }
        if (routable)
            names << it.key();
    }
    names.sort();
    return names;
}

QString InfoManager::getNetworkInterfaceDisplayName(const QString &name) const
{
    return ni->interfaceDisplayName(name);
}

NetInterfaceStatsMap InfoManager::getInterfaceStats() const
{
    return ni->getInterfaceStats();
}

/********************
 * System Provider
 *******************/
QFileInfoList InfoManager::getCrashReports() const
{
    return si->getCrashReports();
}

QFileInfoList InfoManager::getAppLogs() const
{
    return si->getAppLogs();
}

QFileInfoList InfoManager::getAppCaches() const
{
    return si->getAppCaches();
}

QFileInfoList InfoManager::getDevToolCaches() const
{
    return si->getDevToolCaches();
}

QFileInfoList InfoManager::getBrokenSymlinks() const
{
    return si->getBrokenSymlinks();
}

QFileInfoList InfoManager::getBrowserPrivacyArtifacts() const
{
    return si->getBrowserPrivacyArtifacts();
}

/********************
 * Process Provider
 *******************/
void InfoManager::updateProcesses()
{
    pi->updateProcesses();
}

QList<Process> InfoManager::collectProcesses()
{
    return pi->collectProcesses();
}

void InfoManager::setProcessList(QList<Process> processes)
{
    pi->setProcessList(std::move(processes));
}

QList<Process> InfoManager::getProcesses() const
{
    return pi->getProcessList();
}

void InfoManager::setCollectProcessDiskIO(bool enabled)
{
    pi->setCollectDiskIO(enabled);
}

void InfoManager::setCollectProcessNetIO(bool enabled)
{
    pi->setCollectNetIO(enabled);
}

void InfoManager::setCollectProcessGpu(bool enabled)
{
    pi->setCollectGpu(enabled);
}

ProcessInfo::NetIoAvailability InfoManager::processNetIoAvailability() const
{
    return pi->netIoAvailability();
}

/********************
 * Thermal Provider
 *******************/
QList<ThermalSensorStatus> InfoManager::thermalStatusesLocked(bool sampleAll) const
{
    const QString json = SettingManager::ins()->getSensorPreferences();
    if (!mSensorPrefsLoaded || json != mSensorPrefsJson) {
        mSensorPrefs = SensorPrefs::fromJson(json);
        mSensorPrefsJson = json;
        mSensorPrefsLoaded = true;
    }

    const QList<ThermalSensor> raw = ti->getSensors();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QList<ThermalSensorStatus> out;
    out.reserve(raw.size());
    for (int i = 0; i < raw.size(); ++i) {
        ThermalSensorStatus st;
        st.sensor = raw.at(i);
        SensorStats &stats = mThermalStats[st.sensor.id];
        // Prime unseen sensors once so the junk heuristics have a reading
        // even when a caller only wants the list.
        if (sampleAll || stats.samples == 0) {
            st.current = ti->getTemperature(i);
            stats.observe(st.current, now);
        } else {
            st.current = stats.last;
        }
        st.stats = stats;
        st.pref = mSensorPrefs.get(st.sensor.id);
        st.eval = SensorPolicy::evaluate(st.sensor, stats, st.pref);
        st.displayName = st.pref.label.isEmpty() ? st.sensor.label : st.pref.label;
        out.append(st);
    }
    return out;
}

QList<ThermalSensor> InfoManager::getThermalSensors() const
{
    QMutexLocker lock(&mThermalMutex);
    QList<ThermalSensor> out;
    for (const ThermalSensorStatus &st : thermalStatusesLocked(false)) {
        if (st.eval.hidden)
            continue;
        ThermalSensor s = st.sensor;
        s.label = st.displayName;
        s.excludedFromCalc = !st.eval.included;
        s.suspectedJunk = st.eval.junk.junk;
        s.junkReason = st.eval.junk.reason;
        out.append(s);
    }
    return out;
}

double InfoManager::getThermalTemperature(int index) const
{
    if (index < 0)
        return 0.0;
    QMutexLocker lock(&mThermalMutex);
    int visible = 0;
    const QList<ThermalSensorStatus> all = thermalStatusesLocked(false);
    for (int raw = 0; raw < all.size(); ++raw) {
        if (all.at(raw).eval.hidden)
            continue;
        if (visible++ != index)
            continue;
        const double t = ti->getTemperature(raw);
        mThermalStats[all.at(raw).sensor.id].observe(t, QDateTime::currentMSecsSinceEpoch());
        return t;
    }
    return 0.0;
}

ThermalSummary InfoManager::getThermalSummary() const
{
    QMutexLocker lock(&mThermalMutex);
    const QList<ThermalSensorStatus> all = thermalStatusesLocked(true);
    QList<double> readings;
    QList<SensorEvaluation> evals;
    for (const ThermalSensorStatus &st : all) {
        readings.append(st.current);
        evals.append(st.eval);
    }
    ThermalSummary sum = SensorPolicy::summarize(readings, evals);
    if (sum.maxIndex >= 0) {
        // Re-express the index in the hidden-filtered list getThermalSensors() returns.
        int visibleIdx = 0;
        for (int i = 0; i < sum.maxIndex; ++i)
            if (!all.at(i).eval.hidden)
                ++visibleIdx;
        sum.maxIndex = visibleIdx;
    }
    return sum;
}

bool InfoManager::hasThermalSensors() const
{
    QMutexLocker lock(&mThermalMutex);
    for (const ThermalSensorStatus &st : thermalStatusesLocked(false))
        if (!st.eval.hidden)
            return true;
    return false;
}

bool InfoManager::hasAnyThermalSensors() const
{
    return ti->hasSensors();
}

QList<ThermalSensorStatus> InfoManager::getThermalSensorStatuses() const
{
    QMutexLocker lock(&mThermalMutex);
    return thermalStatusesLocked(true);
}

void InfoManager::setSensorPref(const QString &sensorId, const SensorPref &pref)
{
    QMutexLocker lock(&mThermalMutex);
    thermalStatusesLocked(false);   // loads the current prefs
    mSensorPrefs.set(sensorId, pref);
    mSensorPrefsJson = mSensorPrefs.toJson();
    SettingManager::ins()->setSensorPreferences(mSensorPrefsJson);
}

void InfoManager::resetSensorPrefs()
{
    QMutexLocker lock(&mThermalMutex);
    mSensorPrefs.clear();
    mSensorPrefsJson = mSensorPrefs.toJson();
    mSensorPrefsLoaded = true;
    SettingManager::ins()->setSensorPreferences(mSensorPrefsJson);
}

QString InfoManager::resolveThermalSensorId(const QString &savedId) const
{
    if (savedId.isEmpty())
        return QString();
    const QList<ThermalSensor> raw = ti->getSensors();
    for (const ThermalSensor &s : raw)
        if (s.id == savedId)
            return s.id;
    for (const ThermalSensor &s : raw)
        if (!s.legacyId.isEmpty() && s.legacyId == savedId)
            return s.id;
    return QString();
}

/********************
 * Fan Provider
 *******************/
QList<FanSensor> InfoManager::getFanSensors() const
{
    return fi->getSensors();
}

int InfoManager::getFanSpeed(int index) const
{
    return fi->getFanSpeed(index);
}

bool InfoManager::hasFanSensors() const
{
    return fi->hasSensors();
}

/********************
 * GPU Provider
 *******************/
QList<GpuDevice> InfoManager::getGpuDevices() const
{
    return gi->getGpuDevices();
}

void InfoManager::updateGpuInfo()
{
    gi->updateGpuInfo();
}

bool InfoManager::hasGpu() const
{
    return gi->hasGpu();
}

QString InfoManager::getGpuDiagnosticReport() const
{
    return gi->getDiagnosticReport();
}

/********************
 * Battery Provider
 *******************/
BatteryData InfoManager::getBatteryData() const
{
    return bi->getBatteryData();
}

BatteryData InfoManager::getBatteryData(int index) const
{
    return bi->getBatteryData(index);
}

int InfoManager::batteryCount() const
{
    return bi->batteryCount();
}

void InfoManager::updateBatteryInfo()
{
    bi->updateBatteryInfo();
}

bool InfoManager::hasBattery() const
{
    return bi->hasBattery();
}

/********************
 * Disk Health Provider
 *******************/
QList<DriveHealth> InfoManager::getDriveHealth() const
{
    return dhi->getDrives();
}

QList<DriveHealth> InfoManager::collectDriveHealth()
{
    return dhi->collectDriveHealth();
}

void InfoManager::setDriveHealth(QList<DriveHealth> drives)
{
    dhi->setDrives(std::move(drives));
}

void InfoManager::refreshDiskHealthElevated(const QString &device)
{
    dhi->refreshHealthElevated(device);
}

void InfoManager::refreshDiskHealthElevatedBatch(const QStringList &devices, bool applySetcap)
{
    QString smartctlPath;
    if (applySetcap)
        smartctlPath = QStandardPaths::findExecutable("smartctl");
    dhi->refreshHealthElevatedBatch(devices, applySetcap, smartctlPath);
}

bool InfoManager::hasDiskHealth() const
{
    return dhi->hasDrives();
}

bool InfoManager::hasSmartctl() const
{
    return dhi->hasSmartctl();
}

/********************
 * Update Provider
 *******************/
UpdateCheckResult InfoManager::checkForSystemUpdates()
{
    return upd->checkForUpdates();
}

QStringList InfoManager::updateSources() const
{
    return upd->availableSources();
}

bool InfoManager::hasUpdateSources() const
{
    return !upd->availableSources().isEmpty();
}

/********************
 * Power Profile Provider
 *******************/
PowerProfileData InfoManager::getPowerProfileData() const
{
    return ppi->getData();
}

bool InfoManager::setPowerProfile(const QString &profile)
{
    return ppi->setProfile(profile);
}

bool InfoManager::hasPowerProfiles() const
{
    return ppi->hasProfiles();
}

void InfoManager::refreshPowerProfile()
{
    ppi->refresh();
}

/********************
 * Boot Analysis / Startup Items
 *******************/
BootAnalysisInfo *InfoManager::bootAnalysisInfo() const
{
    return bai.get();
}

StartupInfo *InfoManager::startupInfo() const
{
    return sui.get();
}

#ifdef Q_OS_LINUX
void InfoManager::updateCpuPsi()
{
    psii->updateCpuPsi();
}

PsiSnapshot InfoManager::getCpuPsi() const
{
    return psii->getCpuSnapshot();
}

void InfoManager::updateMemoryPsi()
{
    psii->updateMemoryPsi();
}

PsiSnapshot InfoManager::getMemoryPsi() const
{
    return psii->getMemorySnapshot();
}

void InfoManager::updateIoPsi()
{
    psii->updateIoPsi();
}

PsiSnapshot InfoManager::getIoPsi() const
{
    return psii->getIoSnapshot();
}

void InfoManager::updateOomdInfo()
{
    oomd->update();
}

OomdSnapshot InfoManager::getOomdSnapshot() const
{
    return oomd->getSnapshot();
}

bool InfoManager::hasOomd() const
{
    return oomd->hasOomd();
}

void InfoManager::updateRaplPower()
{
    rapl->update();
}

RaplPowerSnapshot InfoManager::getRaplPower() const
{
    return rapl->getSnapshot();
}

bool InfoManager::hasRaplPower() const
{
    return rapl->isAvailable();
}
#endif
