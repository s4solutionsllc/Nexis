#ifndef RESOURCE_ALERT_MONITOR_H
#define RESOURCE_ALERT_MONITOR_H

#include <QObject>
#include <QElapsedTimer>
#include <QList>

#include <Utils/sustained_threshold_tracker.h>

class DataRefreshService;
class InfoManager;
class SettingManager;
struct MemorySnapshot;

// SSO-27148: tray alerts for CPU %, memory % and hottest-sensor temperature
// that fire only once the metric has stayed above its threshold for the
// configured number of seconds (0 = fire immediately), then stay quiet for
// kCooldownMs. Owns no UI: App turns alertTriggered() into a tray balloon.
//
// Samples come from DataRefreshService through background subscriptions, so
// evaluation carries on while the window is hidden. The disk threshold is held
// here too, but DashboardPage does that check.
class ResourceAlertMonitor : public QObject
{
    Q_OBJECT

public:
    enum Metric { Cpu, Memory, Temp, MetricCount };

    static constexpr qint64 kCooldownMs = 10 * 60 * 1000;

    static SustainedThresholdTracker::Config trackerConfig(Metric metric, int threshold,
                                                           int durationSecs);

    explicit ResourceAlertMonitor(QObject *parent = nullptr,
                                  DataRefreshService *refresh = nullptr,
                                  InfoManager *infoManager = nullptr,
                                  SettingManager *settings = nullptr);

    // Re-read thresholds/durations from SettingManager and adjust which
    // DataRefreshService signals are subscribed.
    void reloadSettings();

signals:
    void alertTriggered(const QString &title, const QString &message);

private slots:
    void onCpuUpdated(const QList<int> &percents);
    void onMemoryUpdated(const MemorySnapshot &snap);
    void onTempUpdated();

private:
    void evaluate(Metric metric, double value);
    void applySubscription(Metric metric, bool wanted);

    DataRefreshService *mRefresh;
    InfoManager *im;
    SettingManager *mSettings;
    QElapsedTimer mClock;
    SustainedThresholdTracker mTrackers[MetricCount];
    int mThresholds[MetricCount] = {};
    int mDurationsSecs[MetricCount] = {};
    bool mSubscribed[MetricCount] = {};
    bool mDiskSubscribed = false;
};

#endif // RESOURCE_ALERT_MONITOR_H
