#ifndef RESOURCE_HISTORY_SERVICE_H
#define RESOURCE_HISTORY_SERVICE_H

#include <QObject>
#include <QTimer>
#include <QList>

#include <Info/memory_info.h>
#include <Tools/resource_history_store.h>

class DataRefreshService;
class SettingManager;

// SSO-10930 / GH#220: persistent, cross-session CPU/load/memory history,
// opt-in and off by default. It holds background subscriptions to Cpu and
// Memory, so it keeps recording while the window is hidden, and aggregates
// (avg/max CPU% over its own 10s window). It never reads CpuInfo itself:
// Linux's CpuInfo keeps delta state in function-local statics, so there must
// be exactly one reader.
class ResourceHistoryService : public QObject
{
    Q_OBJECT

public:
    static ResourceHistoryService *ins();

    void setEnabled(bool enabled);
    bool isEnabled() const { return mEnabled; }

    // Read access for the Resources page's historical view + CSV export.
    QList<ResourceHistoryStore::Bucket> queryBuckets(qint64 fromTs, qint64 toTs, qint64 bucketSecs) const;
    QList<ResourceHistoryStore::Sample> queryRaw(qint64 fromTs, qint64 toTs) const;
    qint64 rowCount() const;
    bool clearAll();

    // Pure aggregation helpers — exposed so tests can exercise the avg/max
    // and NULL-tolerance math (F2) without a running timer or live signals.
    static ResourceHistoryStore::Sample makeLiveSample(
        qint64 ts, double cpuSum, double cpuMax, int cpuSampleCount,
        const QList<double> &loadAvgs, bool hasMemSnapshot, const MemorySnapshot &mem);

signals:
    void historyChanged();

private slots:
    void onHistoryTick();
    void onFlushTick();
    void onPruneTick();
    void onCpuUpdated(const QList<int> &percents, double clockGHz, const QList<double> &loadAvgs);
    void onMemoryUpdated(const MemorySnapshot &snap);

private:
    explicit ResourceHistoryService(DataRefreshService *refreshService = nullptr,
                                     SettingManager *settingManager = nullptr,
                                     QObject *parent = nullptr);

    static ResourceHistoryService *instance;

    void flush();
    void resetLiveAccumulators();
    QString dbPath() const;

    DataRefreshService *mRefresh;
    SettingManager *mSettings;

    ResourceHistoryStore mStore;

    QTimer *mHistoryTimer;
    QTimer *mFlushTimer;
    QTimer *mPruneTimer;

    bool mEnabled = false;

    QList<ResourceHistoryStore::Sample> mPendingBuffer;

    // Live-aggregation accumulators, reset every 10s tick.
    double mLiveCpuSum = 0.0;
    double mLiveCpuMax = 0.0;
    int mLiveCpuCount = 0;
    QList<double> mLastLoadAvgs;
    bool mHasMemSnapshot = false;
    MemorySnapshot mLastMemSnapshot;
};

#endif // RESOURCE_HISTORY_SERVICE_H
