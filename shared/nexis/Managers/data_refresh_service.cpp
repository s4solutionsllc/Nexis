#include "data_refresh_service.h"
#include "Managers/info_manager.h"
#include "Managers/setting_manager.h"
#include "Managers/tool_manager.h"
#include "signal_mapper.h"
#include <Utils/command_util.h>

#include <QtConcurrent>

#ifdef Q_OS_MACOS
#include <Tools/repo_health_checker_macos.h>
#endif

DataRefreshService *DataRefreshService::instance = nullptr;

DataRefreshService::DataRefreshService(InfoManager *infoManager,
                                       SettingManager *settingManager,
                                       QObject *parent)
    : QObject(parent),
      im(infoManager ? infoManager : InfoManager::ins()),
      sm(settingManager ? settingManager : SettingManager::ins()),
      mFastTimer(new QTimer(this)),
      mMediumTimer(new QTimer(this)),
      mSlowTimer(new QTimer(this)),
      mProcessTimer(new QTimer(this)),
      mUpdateTimer(new QTimer(this)),
      mPaused(false),
      mProcessPaused(true),
      mUpdateCheckRunning(false)
{
    // SSO-351: networkPerInterfaceUpdated crosses threads via a queued
    // connection (NetUsageTracker lives on the UI thread, DRS samples on a
    // worker tick). Qt cannot marshal a custom type across threads without a
    // registered metatype — without these calls the slot is silently never
    // invoked, exactly the symptom the SSO-351 fix is meant to resolve.
    // Register before the first connect() below so the queue is wired up
    // correctly from the start.
    qRegisterMetaType<NetInterfaceStats>("NetInterfaceStats");
    qRegisterMetaType<NetInterfaceStatsMap>("NetInterfaceStatsMap");
#ifdef Q_OS_LINUX
    // FW-11 (SSO-3739): OomdSnapshot crosses threads via a queued connection
    // (Resources page lives on the UI thread, the medium tick may dispatch
    // from a worker once we offload). Register the metatypes so the queue
    // marshals correctly even before the first connect() lands.
    qRegisterMetaType<OomdEvent>("OomdEvent");
    qRegisterMetaType<OomdSnapshot>("OomdSnapshot");
#endif

    connect(mFastTimer, &QTimer::timeout, this, &DataRefreshService::onFastTick);
    connect(mMediumTimer, &QTimer::timeout, this, &DataRefreshService::onMediumTick);
    connect(mSlowTimer, &QTimer::timeout, this, &DataRefreshService::onSlowTick);
    // The process list is only drawn in the main window.
    connect(mProcessTimer, &QTimer::timeout, this, [this]() {
        if (!mAppHidden)
            onProcessTick();
    });
    connect(mUpdateTimer, &QTimer::timeout, this, &DataRefreshService::onUpdateTick);

    connect(SignalMapper::ins(), &SignalMapper::sigAppVisibilityChanged,
            this, [this](bool visible) {
        mAppHidden = !visible;
        if (visible)
            resume();
        else
            pause();
    });

    // FR-105: downshift cadence when the main window loses focus. Full rate
    // resumes on focus restore. Battery transitions feed off the existing
    // batteryUpdated signal — no extra polling.
    connect(SignalMapper::ins(), &SignalMapper::sigAppFocusChanged,
            this, [this](bool focused) {
        mFocused = focused;
        recomputePowerMode();
    });

    connect(this, &DataRefreshService::batteryUpdated,
            this, [this](const BatteryData &data) {
        const bool onBattery = !data.isPluggedIn;
        if (onBattery != mOnBattery) {
            mOnBattery = onBattery;
            recomputePowerMode();
        }
    });
}

DataRefreshService *DataRefreshService::ins()
{
    if (!instance)
        instance = new DataRefreshService;
    return instance;
}

void DataRefreshService::start()
{
    mStopped = false;
    mPaused = false;

    // Fire immediate ticks so pages have data before first paint
    onFastTick();
    onMediumTick();
    // Always kick off the slow tick — onSlowTick() handles the
    // not-yet-discovered case by running collectDriveHealth() on a worker
    // thread (FR-96, WI-03). This is async; the main thread is not blocked.
    onSlowTick();

    mFastTimer->start(1000);
    mMediumTimer->start(5000);
    mSlowTimer->start(30000);

    if (im->hasUpdateSources()) {
        onUpdateTick();
        mUpdateTimer->start(3600000);
    }
}

void DataRefreshService::stop()
{
    mFastTimer->stop();
    mMediumTimer->stop();
    mSlowTimer->stop();
    mProcessTimer->stop();
    mUpdateTimer->stop();
    mPaused = true;
    mStopped = true;
}

void DataRefreshService::setPowerMode(PowerMode mode)
{
    if (mode == mPowerMode)
        return;

    mPowerMode = mode;
    applyIntervals();
}

void DataRefreshService::applyIntervals()
{
    // Cadence intervals, in ms. Values are first-pass guesses intended to be
    // tuned empirically. While paused only background subscriptions sample,
    // always at the Unfocused cadence.
    int fastMs = 1000;
    int mediumMs = 5000;
    int slowMs = 30000;

    switch (mPaused ? PowerMode::Unfocused : mPowerMode) {
    case PowerMode::Normal:
        fastMs = 1000;  mediumMs = 5000;   slowMs = 30000;  break;
    case PowerMode::Battery:
        fastMs = 2000;  mediumMs = 10000;  slowMs = 60000;  break;
    case PowerMode::Unfocused:
        fastMs = 5000;  mediumMs = 30000;  slowMs = 60000;  break;
    }

    // setInterval restarts a running timer, so only touch the ones that change.
    // It also applies to stopped timers, so resume() picks up the current tier.
    // The process and update timers have their own cadence.
    const auto apply = [](QTimer *timer, int ms) {
        if (timer->interval() != ms)
            timer->setInterval(ms);
    };
    apply(mFastTimer, fastMs);
    apply(mMediumTimer, mediumMs);
    apply(mSlowTimer, slowMs);
}

bool DataRefreshService::isCpuPayloadEmittable(const QList<int> &percents)
{
    // Producer convention: index 0 = overall %, indices 1..N = per-core %.
    // CpuInfo returns an empty list on a transient host_processor_info /
    // /proc/stat failure; the Resources page indexes .at(j+1), so an
    // empty payload would UB on the first per-core read. Drop the tick.
    return !percents.isEmpty();
}

void DataRefreshService::recomputePowerMode()
{
    PowerMode target = PowerMode::Normal;
    if (!mFocused && mLiveSurfaces == 0)
        target = PowerMode::Unfocused;   // unfocused dominates — most aggressive
    else if (mOnBattery)
        target = PowerMode::Battery;
    setPowerMode(target);
}

void DataRefreshService::subscribe(Signal s, bool background)
{
    const int idx = static_cast<int>(s);
    if (idx < 0 || idx >= static_cast<int>(Signal::_Count))
        return;
    ++mSubscriberCounts[idx];
    if (background) {
        ++mBackgroundCounts[idx];
        syncPausedTimers();
    }
}

void DataRefreshService::unsubscribe(Signal s, bool background)
{
    const int idx = static_cast<int>(s);
    if (idx < 0 || idx >= static_cast<int>(Signal::_Count))
        return;
    if (background) {
        if (mBackgroundCounts[idx] == 0)
            return;
        --mBackgroundCounts[idx];
    }
    if (mSubscriberCounts[idx] > 0)
        --mSubscriberCounts[idx];
    if (background)
        syncPausedTimers();
}

bool DataRefreshService::hasSubscribers(Signal s) const
{
    const int idx = static_cast<int>(s);
    if (idx < 0 || idx >= static_cast<int>(Signal::_Count))
        return false;
    return (mPaused ? mBackgroundCounts[idx] : mSubscriberCounts[idx]) > 0;
}

void DataRefreshService::syncPausedTimers()
{
    if (!mPaused || mStopped)
        return;

    bool wanted = false;
    for (int count : mBackgroundCounts)
        wanted = wanted || count > 0;

    for (QTimer *timer : {mFastTimer, mMediumTimer}) {
        if (!wanted)
            timer->stop();
        else if (!timer->isActive())
            timer->start();
    }
}

void DataRefreshService::pause()
{
    if (mPaused)
        return;

    // Don't pause in kiosk mode — monitoring display must stay live
    if (sm->getKioskMode() || mLiveSurfaces > 0)
        return;

    mPaused = true;
    applyIntervals();
    mSlowTimer->stop();
    mProcessTimer->stop();
    mUpdateTimer->stop();
    syncPausedTimers();
    emit pausedChanged(true);
}

void DataRefreshService::resume()
{
    if (!mPaused || mStopped)
        return;

    mPaused = false;
    applyIntervals();
    emit pausedChanged(false);

    // Immediate refresh to bring UI up to date
    onFastTick();
    onMediumTick();
    // Skip onSlowTick — smartctl is expensive; let the 30s timer handle it
    // Skip onUpdateTick — too slow; let the hourly timer handle it

    mFastTimer->start();
    mMediumTimer->start();
    mSlowTimer->start();
    if (!mProcessPaused)
        mProcessTimer->start();
    if (im->hasUpdateSources())
        mUpdateTimer->start();
}

bool DataRefreshService::isPaused() const
{
    return mPaused;
}

void DataRefreshService::addLiveSurface()
{
    ++mLiveSurfaces;
    recomputePowerMode();
    resume();
}

void DataRefreshService::removeLiveSurface()
{
    if (mLiveSurfaces == 0)
        return;
    --mLiveSurfaces;
    recomputePowerMode();
    if (mAppHidden)
        pause();
}

void DataRefreshService::setProcessRefreshInterval(int ms)
{
    mProcessTimer->setInterval(ms);
}

void DataRefreshService::pauseProcessTimer()
{
    if (mProcessPaused)
        return;
    mProcessPaused = true;
    mProcessTimer->stop();
}

void DataRefreshService::resumeProcessTimer()
{
    if (!mProcessPaused)
        return;
    mProcessPaused = false;
    if (!mPaused) {
        onProcessTick();
        mProcessTimer->start(mProcessTimer->interval() > 0 ? mProcessTimer->interval() : 1000);
    }
}

void DataRefreshService::triggerDiskHealthCheck()
{
    onSlowTick();
}

void DataRefreshService::triggerProcessRefresh()
{
    onProcessTick();
}

void DataRefreshService::triggerUpdateCheck()
{
    onUpdateTick();
}

void DataRefreshService::triggerRepoHealthCheck()
{
    if (mRepoHealthRunning)
        return;

    mRepoHealthRunning = true;
    QtConcurrent::run([this]() {
        RepoHealthChecker *checker = ToolManager::ins()->repoHealthChecker();
        RepoHealthCache cache;
#ifdef Q_OS_MACOS
        auto *macChecker = dynamic_cast<RepoHealthCheckerMac *>(checker);
        if (macChecker)
            cache = macChecker->checkBrewPackages(ToolManager::ins()->packageTool()->getPackages());
#else
        cache = checker->checkAll(ToolManager::ins()->getSourceList());
#endif
        QMetaObject::invokeMethod(this, [this, cache]() {
            mRepoHealthRunning = false;
            mLastRepoHealthCache = cache;
            mHasLastRepoHealthCache = true;
            emit repoHealthChecked(cache);
        }, Qt::QueuedConnection);
    });
}

void DataRefreshService::onFastTick()
{
    // FR-103: gate each block on at least one subscribed page. When both
    // Dashboard and Resources are deactivated (or haven't been constructed
    // yet under lazy-page construction / FR-97), these samples do nothing.
    //
    // Accepted tradeoff: CPU/network rate deltas skip a beat on first
    // reactivation because their baseline state is stale. UI pages tolerate
    // the one-tick blip without visible artifacts.

    if (hasSubscribers(Signal::Cpu)) {
        QList<int> percents = im->getCpuPercents();
        if (isCpuPayloadEmittable(percents)) {
            double clockGHz = im->getCpuClock() / 1000.0;
            QList<double> loadAvgs = im->getCpuLoadAvgs();
            emit cpuUpdated(percents, clockGHz, loadAvgs);
        }
    }

    if (hasSubscribers(Signal::Memory)) {
        im->updateMemoryInfo();
        MemorySnapshot snap;
        snap.used = im->getMemUsed();
        snap.total = im->getMemTotal();
        snap.swapUsed = im->getSwapUsed();
        snap.swapTotal = im->getSwapTotal();
        snap.wired = im->getMemWired();
        snap.active = im->getMemActive();
        snap.inactive = im->getMemInactive();
        snap.compressed = im->getMemCompressed();
        snap.available = im->getMemAvailable();
        snap.cached = im->getMemCached();
        snap.pressureLevel = im->getMemPressureLevel();
        emit memoryUpdated(snap);
    }

    if (hasSubscribers(Signal::Network)) {
        im->updateNetworkBytes();
        emit networkUpdated(im->getRXbytes(), im->getTXbytes());
        emit networkPerInterfaceUpdated(im->getInterfaceStats());
    }

    if (hasSubscribers(Signal::DiskIO))
        emit diskIOUpdated(im->getDiskIO());

    if (hasSubscribers(Signal::Gpu) && im->hasGpu()) {
        im->updateGpuInfo();
        emit gpuUpdated(im->getGpuDevices());
    }

    if (hasSubscribers(Signal::Battery) && im->hasBattery()) {
        im->updateBatteryInfo();
        emit batteryUpdated(im->getBatteryData());
    }

#ifdef Q_OS_LINUX
    if (hasSubscribers(Signal::Psi)) {
        im->updateCpuPsi();
        im->updateMemoryPsi();
        im->updateIoPsi();
        emit psiUpdated(im->getCpuPsi(), im->getMemoryPsi(), im->getIoPsi());
    }

    // SSO-15378: package power draw is transient, sample it at the same
    // cadence as CPU utilization rather than the 5 s medium tick.
    if (hasSubscribers(Signal::Power)) {
        im->updateRaplPower();
        emit powerUpdated(im->getRaplPower());
    }
#endif

    // Temperature and fan have been moved to onMediumTick (FR-104).
}

void DataRefreshService::onMediumTick()
{
    // FR-101 + FR-103: QStorageInfo::mountedVolumes() goes off-thread, and
    // we only run it when a page is subscribed to diskUsage (Dashboard).
    if (hasSubscribers(Signal::DiskUsage) && !mDiskUsageRunning) {
        mDiskUsageRunning = true;
        QtConcurrent::run([this] {
            QList<Disk> disks = im->collectDiskInfo();
            QMetaObject::invokeMethod(this, [this, disks] {
                im->setDisks(disks);
                mDiskUsageRunning = false;
                emit diskUsageUpdated(disks);
            }, Qt::QueuedConnection);
        });
    }

    // FR-104: temp/fan sampling piggybacks on the 5 s medium tick.
    if (hasSubscribers(Signal::Temp) && im->hasThermalSensors())
        emit tempUpdated();

    if (hasSubscribers(Signal::Fan) && im->hasFanSensors())
        emit fanUpdated();

#ifdef Q_OS_LINUX
    // FW-11 (SSO-3739) / SSO-26717 (B3): systemd-oomd / cgroup v2
    // observability. `systemctl show` and the journalctl walk fork real
    // processes and are noticeably heavier than a /proc read, so this must
    // not run synchronously on the GUI thread — offload to a QtConcurrent
    // worker and publish the result on the UI thread, mirroring
    // onSlowTick()/onProcessTick(). OOM kills are rare, so throttle to at
    // most once per 30s even under a faster medium-tick cadence (FR-105).
    if (hasSubscribers(Signal::Oomd) && !mOomdRunning
            && (!mOomdElapsedTimer.isValid() || mOomdElapsedTimer.hasExpired(30000))) {
        mOomdRunning = true;
        mOomdElapsedTimer.start();
        QtConcurrent::run([this]() {
            im->updateOomdInfo();
            const OomdSnapshot snap = im->getOomdSnapshot();
            QMetaObject::invokeMethod(this, [this, snap]() {
                mOomdRunning = false;
                emit oomdUpdated(snap);
            }, Qt::QueuedConnection);
        });
    }
#endif
}

void DataRefreshService::onSlowTick()
{
    if (mDiskHealthRunning)
        return;

    mDiskHealthRunning = true;
    QtConcurrent::run([this]() {
        // FR-96: discovery is deferred off the main thread; this fires every
        // 30 s once the main window has painted.
        // WI-03: the worker builds a fresh QList<DriveHealth> locally without
        // touching the cached mDrives, and the UI thread publishes the result
        // via setDriveHealth(). This avoids a data race between this worker
        // and UI-thread accessors (getDriveHealth / refreshDiskHealthElevated*).
        QList<DriveHealth> drives = im->collectDriveHealth();
        QMetaObject::invokeMethod(this, [this, drives]() {
            im->setDriveHealth(drives);
            mDiskHealthRunning = false;
            emit diskHealthUpdated(im->getDriveHealth()); // includes unlocked readings
        }, Qt::QueuedConnection);
    });
}

void DataRefreshService::onProcessTick()
{
    // WI-21 (SSO-3383, audit M2): updateProcesses() forks `ps` on macOS
    // (waitForFinished cap of 30 s) and walks /proc on Linux — both can
    // stall the GUI on a loaded system. Off-load the collect onto a
    // QtConcurrent worker and publish on the UI thread, same pattern as
    // onSlowTick().
    if (mProcessRunning)
        return;

    mProcessRunning = true;
    QtConcurrent::run([this]() {
        QList<Process> processes = im->collectProcesses();
        const QString user = im->getUserName();
        QMetaObject::invokeMethod(this, [this, processes, user]() {
            im->setProcessList(processes);
            mProcessRunning = false;
            emit processesUpdated(processes, user);
        }, Qt::QueuedConnection);
    });
}

void DataRefreshService::onUpdateTick()
{
    if (mUpdateCheckRunning || !im->hasUpdateSources())
        return;

    mUpdateCheckRunning = true;
    QtConcurrent::run([this, token = CommandUtil::cancelToken()]() {
        const CommandUtil::CancellableScope scope(token);
        UpdateCheckResult result = im->checkForSystemUpdates();
        const bool cancelled = CommandUtil::isCancelled();
        QMetaObject::invokeMethod(this, [this, result, cancelled]() {
            mUpdateCheckRunning = false;
            if (cancelled)
                return;
            mLastUpdateCheckResult = result;
            mHasLastUpdateCheckResult = true;
            emit systemUpdatesChecked(result);
        }, Qt::QueuedConnection);
    });
}
