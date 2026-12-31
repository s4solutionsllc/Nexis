#ifndef INFO_MANAGER_H
#define INFO_MANAGER_H

#include <QMutex>
#include <QObject>
#include <memory>

#include <Info/cpu_info.h>
#include <Info/disk_info.h>
#include <Info/memory_info.h>
#include <Info/network_info.h>
#include <Info/system_info.h>
#include <Info/process_info.h>
#include <Info/thermal_info.h>
#include <Info/sensor_policy.h>
#include <Info/fan_info.h>
#include <Info/gpu_info.h>
#include <Info/battery_info.h>
#include <Info/disk_health_info.h>
#include <Info/update_info.h>
#include <Info/power_profile_info.h>
#include <Info/boot_analysis_info.h>
#include <Info/startup_info.h>
#ifdef Q_OS_LINUX
#include <Info/psi_info.h>
#include <Info/oomd_snapshot.h>
#include <Info/rapl_power_info.h>
class OomdInfoLinux;
#endif

class InfoManager
{
public:
    static InfoManager *ins();

    // System / CPU descriptive strings (facade over SystemInfo / CpuInfo).
    // Added in WI-27 so pages don't need to stack-construct platform subclasses.
    QString getHostname() const;
    QString getPlatform() const;
    QString getDistribution() const;
    QString getKernel() const;
    QString getCpuModel() const;
    QString getCpuSpeed() const;
    QString getCpuCoreLabel() const;
    int getCpuPhysicalCoreCount() const;

    int getCpuCoreCount() const;
    QList<int> getCpuPercents() const;
    QList<double> getCpuLoadAvgs() const;
    double getCpuClock() const;
    QList<double> getCpuClocks() const;

    quint64 getSwapUsed() const;
    quint64 getSwapTotal() const;
    quint64 getMemUsed() const;
    quint64 getMemTotal() const;
    quint64 getMemWired() const;
    quint64 getMemActive() const;
    quint64 getMemInactive() const;
    quint64 getMemCompressed() const;
    quint64 getMemAvailable() const;
    quint64 getMemCached() const;
    int getMemPressureLevel() const;
    void updateMemoryInfo();

    void updateNetworkBytes();
    quint64 getRXbytes() const;
    quint64 getTXbytes() const;
    QString getDefaultNetworkInterface() const;
    QStringList getNetworkInterfaceNames() const;
    QString getNetworkInterfaceDisplayName(const QString &name) const;
    NetInterfaceStatsMap getInterfaceStats() const;

    QList<Disk> getDisks() const;
    QList<quint64> getDiskIO();
    void updateDiskInfo();

    // FR-101: thread-safe pair. collectDiskInfo() walks QStorageInfo without
    // mutating the cache (safe to call from a worker); setDisks() assigns
    // the result (must be called on the UI thread).
    QList<Disk> collectDiskInfo() const;
    void setDisks(QList<Disk> disks);

    QFileInfoList getCrashReports() const;
    QFileInfoList getAppLogs() const;
    QFileInfoList getAppCaches() const;
    QFileInfoList getDevToolCaches() const;
    QFileInfoList getBrokenSymlinks() const;
    QFileInfoList getBrowserPrivacyArtifacts() const;

    void updateProcesses();
    // WI-21: thread-safe publish pair, mirrors collectDiskInfo()/setDisks()
    // and collectDriveHealth()/setDriveHealth() (WI-03). collectProcesses()
    // runs the per-PID walk + any forks (`ps` on macOS) into a local list,
    // safe to call from a QtConcurrent worker; setProcessList() assigns the
    // cache on the UI thread (DataRefreshService hops via invokeMethod).
    QList<Process> collectProcesses();
    void setProcessList(QList<Process> processes);
    QList<Process> getProcesses() const;
    QString getUserName() const;
    QStringList getUserList() const;
    QStringList getGroupList() const;

    // FR-108 / FR-115: toggle per-PID I/O and GPU collection based on
    // Processes-page column visibility. Skips /proc/<pid>/io reads (Linux),
    // the nettop fork (macOS), and /proc/<pid>/fdinfo + nvidia-smi pmon
    // (Linux) when the matching columns are all hidden.
    void setCollectProcessDiskIO(bool enabled);
    void setCollectProcessNetIO(bool enabled);
    void setCollectProcessGpu(bool enabled);

    // SSO-15379: lets the Processes page show a real message instead of
    // silent blank/zero data when the per-process network source is
    // missing a tool or permission.
    ProcessInfo::NetIoAvailability processNetIoAvailability() const;

    QList<QString> getDevices();
    QList<QString> getFileSystemTypes();

    // SSO-29041: these honour the user's sensor preferences. getThermalSensors()
    // lists only sensors the user has not hidden (labels carry the user's
    // friendly names, excludedFromCalc/suspectedJunk are filled in) and
    // getThermalTemperature(index) indexes that same list. getThermalSummary()
    // averages/maxes only sensors that are included in calculations; its
    // maxIndex indexes getThermalSensors().
    QList<ThermalSensor> getThermalSensors() const;
    double getThermalTemperature(int index) const;
    ThermalSummary getThermalSummary() const;
    bool hasThermalSensors() const;
    // True if any temperature sensor exists, hidden or not (keeps "Manage sensors" reachable).
    bool hasAnyThermalSensors() const;

    // Every discovered sensor (hidden ones too) with live value, session
    // min/max, junk verdict and the user's choices, for the management dialog.
    QList<ThermalSensorStatus> getThermalSensorStatuses() const;
    void setSensorPref(const QString &sensorId, const SensorPref &pref);
    void resetSensorPrefs();
    // Maps a saved sensor id (including pre-SSO-29041 "<chip>/temp<N>" ids) to
    // a current sensor id; empty when nothing matches. Legacy ids that were
    // ambiguous resolve to the first matching device.
    QString resolveThermalSensorId(const QString &savedId) const;

    QList<FanSensor> getFanSensors() const;
    int getFanSpeed(int index) const;
    bool hasFanSensors() const;

    QList<GpuDevice> getGpuDevices() const;
    void updateGpuInfo();
    bool hasGpu() const;
    QString getGpuDiagnosticReport() const;

    BatteryData getBatteryData() const;
    BatteryData getBatteryData(int index) const;
    int batteryCount() const;
    void updateBatteryInfo();
    bool hasBattery() const;

    QList<DriveHealth> getDriveHealth() const;
    // WI-03: thread-safe publish pair, mirrors collectDiskInfo()/setDisks().
    // collectDriveHealth() runs the smartctl fork into a local list (safe to
    // call from a QtConcurrent worker); setDriveHealth() assigns the cache and
    // must be called on the UI thread.
    QList<DriveHealth> collectDriveHealth();
    void setDriveHealth(QList<DriveHealth> drives);
    void refreshDiskHealthElevated(const QString &device);
    void refreshDiskHealthElevatedBatch(const QStringList &devices);
    QString permanentSmartAccessPath() const;
    bool hasDiskHealth() const;
    bool hasSmartctl() const;

    UpdateCheckResult checkForSystemUpdates();
    QStringList updateSources() const;
    bool hasUpdateSources() const;

    PowerProfileData getPowerProfileData() const;
    bool setPowerProfile(const QString &profile);
    bool hasPowerProfiles() const;
    void refreshPowerProfile();

    // Boot analysis / startup item providers — owned platform-specific
    // subclasses. Pages and services should use these instead of
    // stack-constructing `*Linux` / `*MacOS` subclasses directly.
    BootAnalysisInfo *bootAnalysisInfo() const;
    StartupInfo      *startupInfo() const;

#ifdef Q_OS_LINUX
    void updateCpuPsi();
    PsiSnapshot getCpuPsi() const;
    // SSO-26721: memory/io join the existing CPU-only PSI, same
    // /proc/pressure/* family.
    void updateMemoryPsi();
    PsiSnapshot getMemoryPsi() const;
    void updateIoPsi();
    PsiSnapshot getIoPsi() const;

    // FW-11 (SSO-3739): systemd-oomd / cgroup v2 observability.
    void updateOomdInfo();
    OomdSnapshot getOomdSnapshot() const;
    bool hasOomd() const;

    // SSO-15378: package power draw via powercap/RAPL.
    void updateRaplPower();
    RaplPowerSnapshot getRaplPower() const;
    bool hasRaplPower() const;
#endif

private:
    InfoManager();

    static InfoManager *instance;

    std::unique_ptr<CpuInfo> ci;
    std::unique_ptr<DiskInfo> di;
    std::unique_ptr<MemoryInfo> mi;
    std::unique_ptr<NetworkInfo> ni;
    std::unique_ptr<SystemInfo> si;
    std::unique_ptr<ProcessInfo> pi;
    std::unique_ptr<ThermalInfo> ti;
    mutable QMutex mThermalMutex;
    mutable QHash<QString, SensorStats> mThermalStats;
    mutable SensorPrefs mSensorPrefs;
    mutable QString mSensorPrefsJson;
    mutable bool mSensorPrefsLoaded = false;
    QList<ThermalSensorStatus> thermalStatusesLocked(bool sampleAll) const;
    std::unique_ptr<FanInfo> fi;
    std::unique_ptr<GpuInfo> gi;
    std::unique_ptr<BatteryInfo> bi;
    std::unique_ptr<DiskHealthInfo> dhi;
    std::unique_ptr<UpdateInfo> upd;
    std::unique_ptr<PowerProfileInfo> ppi;
    std::unique_ptr<BootAnalysisInfo> bai;
    std::unique_ptr<StartupInfo> sui;
#ifdef Q_OS_LINUX
    std::unique_ptr<PsiInfo> psii;
    std::unique_ptr<OomdInfoLinux> oomd;
    std::unique_ptr<RaplPowerInfo> rapl;
#endif
};

#endif // INFO_MANAGER_H
