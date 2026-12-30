#ifndef HEALTH_SCORE_FEED_H
#define HEALTH_SCORE_FEED_H

#include <QObject>
#include <QList>

#include "health_score_calculator.h"

struct MemorySnapshot;
struct Disk;
struct DriveHealth;
struct BatteryData;

// SSO-29038: the always-on glanceable surfaces (TrayHealthMonitor and
// MiniMonitorWindow) used to each wire CPU/MEM/DSK only into their own
// HealthScoreCalculator, so they showed a different number from the Dashboard
// tile (which also scores temp/battery/SMART) on the same machine. This owns
// that wiring once: subscribes to every signal the score needs, feeds every
// component present on the machine through HealthScoreCalculator::apply*, and
// emits changed() after each update. Disabled by default; setEnabled(true)
// subscribes, setEnabled(false) unsubscribes (FR-103 subscriber counting).
class HealthScoreFeed : public QObject
{
    Q_OBJECT

public:
    // background: keep sampling while the main window is hidden.
    explicit HealthScoreFeed(QObject *parent = nullptr, bool background = false);
    ~HealthScoreFeed() override;

    void setEnabled(bool enabled);
    bool isEnabled() const { return mEnabled; }

    const HealthScoreCalculator &calculator() const { return mCalculator; }

signals:
    void changed();

public slots:
    // Public so tests can drive the feed with synthetic snapshots without a
    // running DataRefreshService.
    void onCpuUpdated(const QList<int> &percents, double clockGHz, const QList<double> &loadAvgs);
    void onMemoryUpdated(const MemorySnapshot &snap);
    void onDiskUsageUpdated(const QList<Disk> &disks);
    void onTempUpdated();
    void onBatteryUpdated(const BatteryData &bat);
    void onDiskHealthUpdated(const QList<DriveHealth> &drives);

private:
    const bool mBackground;
    bool mEnabled = false;
    bool mHasTemp = false;
    bool mHasBattery = false;
    HealthScoreCalculator mCalculator;
};

#endif // HEALTH_SCORE_FEED_H
