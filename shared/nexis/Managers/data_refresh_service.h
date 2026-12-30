#ifndef DATA_REFRESH_SERVICE_H
#define DATA_REFRESH_SERVICE_H

#include <QObject>
#include <QTimer>
#include <QList>
#include <QElapsedTimer>

#include <Info/disk_info.h>
#include <Info/gpu_info.h>
#include <Info/memory_info.h>
#include <Info/network_info.h>
#include <Info/battery_info.h>
#include <Info/disk_health_info.h>
#include <Info/process.h>
#include <Info/update_info.h>
#include <Tools/repo_health_types.h>
#ifdef Q_OS_LINUX
#include <Info/psi_info.h>
#include <Info/oomd_snapshot.h>
#include <Info/rapl_power_info.h>
#endif

class InfoManager;
class SettingManager;

class DataRefreshService : public QObject
{
    Q_OBJECT

public:
    // FR-103: pages subscribe to the signals they render so DataRefreshService
    // can skip the expensive sample (notably nvidia-smi, QStorageInfo walks)
    // when no page is interested. Counters are keyed by enum index.
    enum class Signal : int {
        Cpu = 0,
        Memory,
        Network,
        DiskIO,
        DiskUsage,
        Gpu,
        Temp,
        Fan,
        Battery,
        Psi,
        Oomd,
        Power,
        _Count
    };

    static DataRefreshService *ins();

    void start();
    void stop();
    void pause();
    void resume();
    bool isPaused() const;
    // An on-screen surface other than the main window (the Mini Monitor) holds
    // one of these while shown: no pause and no unfocused downshift meanwhile.
    void addLiveSurface();
    void removeLiveSurface();
    void setProcessRefreshInterval(int ms);
    void pauseProcessTimer();
    void resumeProcessTimer();
    void triggerUpdateCheck();
    void triggerRepoHealthCheck();
    void triggerDiskHealthCheck();
    void triggerProcessRefresh();

    // Subscriber counting — pages call these from onPageActivated /
    // onPageDeactivated. Idempotent across many pages.
    // A background subscription also counts while paused, and keeps the fast and
    // medium timers running at the Unfocused cadence.
    void subscribe(Signal s, bool background = false);
    void unsubscribe(Signal s, bool background = false);
    bool hasSubscribers(Signal s) const;

    // FR-105: cadence tiers. The service picks one based on focus state
    // (sigAppFocusChanged) and whether the laptop is on battery. Minimized
    // to tray goes through pause() instead.
    enum class PowerMode { Normal, Battery, Unfocused };
    void setPowerMode(PowerMode mode);
    PowerMode powerMode() const { return mPowerMode; }

    // SSO-3380 / WI-18: producers (`host_processor_info` on macOS, `/proc/stat`
    // on Linux) return an empty list on a transient read failure. Consumers
    // index `.at(0)` (Dashboard) and `.at(j+1)` (Resources per-core), so a
    // bare emit on failure is UB. Gate the emit on this predicate so a
    // transient sample loss skips a tick instead of crashing.
    static bool isCpuPayloadEmittable(const QList<int> &percents);

    // BUG-110: cached copy of the last result emitted by systemUpdatesChecked /
    // repoHealthChecked. Pages constructed lazily (FR-97) connect too late to
    // catch the startup emission; they query these on activation to backfill
    // the initial state. hasLastUpdateCheckResult() distinguishes "never ran"
    // from "ran and found zero updates".
    bool hasLastUpdateCheckResult() const { return mHasLastUpdateCheckResult; }
    const UpdateCheckResult &lastUpdateCheckResult() const { return mLastUpdateCheckResult; }
    bool hasLastRepoHealthCache() const { return mHasLastRepoHealthCache; }
    const RepoHealthCache &lastRepoHealthCache() const { return mLastRepoHealthCache; }

signals:
    void pausedChanged(bool paused);
    void cpuUpdated(const QList<int> &percents, double clockGHz, const QList<double> &loadAvgs);
    void memoryUpdated(const MemorySnapshot &snap);
    void networkUpdated(quint64 rxBytes, quint64 txBytes);
    // SSO-351: per-interface RX/TX snapshot. Emitted alongside
    // networkUpdated so NetUsageTracker can record stats for every
    // up+running interface, not just the default one.
    void networkPerInterfaceUpdated(const NetInterfaceStatsMap &stats);
    void diskIOUpdated(const QList<quint64> &io);
    void gpuUpdated(const QList<GpuDevice> &devices);
    void tempUpdated();
    void fanUpdated();
    void batteryUpdated(const BatteryData &data);
    void diskUsageUpdated(const QList<Disk> &disks);
#ifdef Q_OS_LINUX
    // SSO-26721: memory/io PSI join the existing CPU-only reading, same tick.
    void psiUpdated(const PsiSnapshot &cpu, const PsiSnapshot &memory, const PsiSnapshot &io);
    // FW-11 (SSO-3739): systemd-oomd / cgroup v2 observability tick.
    void oomdUpdated(const OomdSnapshot &snap);
    // SSO-15378: powercap/RAPL package power tick.
    void powerUpdated(const RaplPowerSnapshot &snap);
#endif
    void diskHealthUpdated(const QList<DriveHealth> &drives);
    void processesUpdated(const QList<Process> &processes, const QString &userName);
    void systemUpdatesChecked(const UpdateCheckResult &result);
    void repoHealthChecked(const RepoHealthCache &cache);

private slots:
    void onFastTick();
    void onMediumTick();
    void onSlowTick();
    void onProcessTick();
    void onUpdateTick();

private:
    explicit DataRefreshService(InfoManager *infoManager = nullptr,
                                SettingManager *settingManager = nullptr,
                                QObject *parent = nullptr);

    static DataRefreshService *instance;

    InfoManager *im;
    SettingManager *sm;

    QTimer *mFastTimer;
    QTimer *mMediumTimer;
    QTimer *mSlowTimer;
    QTimer *mProcessTimer;
    QTimer *mUpdateTimer;

    bool mPaused;
    bool mStopped = false;
    bool mProcessPaused;
    bool mAppHidden = false;
    int mLiveSurfaces = 0;
    bool mUpdateCheckRunning;
    bool mDiskHealthRunning = false;
    bool mDiskUsageRunning = false;
    bool mRepoHealthRunning = false;
    // WI-21 (SSO-3383): guards re-entry while the off-thread updateProcesses
    // worker is in flight, mirroring mDiskHealthRunning for onSlowTick.
    bool mProcessRunning = false;
#ifdef Q_OS_LINUX
    // SSO-26717 (B3): guards re-entry while the off-thread oomd query
    // (systemctl show + journalctl) is in flight, and throttles it to at
    // most once per 30s even though the medium tick itself can fire faster
    // (FR-105 power modes) — OOM kills are rare, so sampling that often is
    // wasted work for a process fork + journal walk.
    bool mOomdRunning = false;
    QElapsedTimer mOomdElapsedTimer;
#endif

    // BUG-110: cache of last emissions so late subscribers can backfill.
    UpdateCheckResult mLastUpdateCheckResult;
    bool mHasLastUpdateCheckResult = false;
    RepoHealthCache mLastRepoHealthCache;
    bool mHasLastRepoHealthCache = false;

    // Subscriber counters, one per Signal enum value.
    int mSubscriberCounts[static_cast<int>(Signal::_Count)] = {0};
    int mBackgroundCounts[static_cast<int>(Signal::_Count)] = {0};

    PowerMode mPowerMode = PowerMode::Normal;
    bool mFocused = true;
    bool mOnBattery = false;

    void recomputePowerMode();
    void applyIntervals();
    void syncPausedTimers();
};

#endif // DATA_REFRESH_SERVICE_H
