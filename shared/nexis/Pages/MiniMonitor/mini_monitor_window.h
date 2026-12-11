#ifndef MINI_MONITOR_WINDOW_H
#define MINI_MONITOR_WINDOW_H

#include <QWidget>
#include <QList>

#include "health_score_feed.h"

class QLabel;
struct MemorySnapshot;
struct Disk;
struct GpuDevice;

// SSO-23855 (Glanceable Surfaces epic): a small, resizable, always-on-top
// window showing the Dashboard health score plus CPU/MEM/DSK usage (plus a GPU row
// when a GPU reports utilization). This
// lives entirely in shared/nexis — it is a QWidget, not a native NSPanel, so
// the same implementation covers both macOS and Linux. Subscribes to
// DataRefreshService only while shown (FR-103 subscriber counting), same
// pattern as TrayHealthMonitor::setEnabled.
class MiniMonitorWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MiniMonitorWindow(QWidget *parent = nullptr);
    ~MiniMonitorWindow() override;

signals:
    // Mirrors the window's actual open/closed state so a Settings checkbox
    // or tray action can stay in sync when the user closes the window
    // directly (native close button) instead of via the toggle.
    void visibilityToggled(bool visible);
    // The compact window had no way back to the main window.
    void openMainWindowRequested();

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private slots:
    void onCpuUpdated(const QList<int> &percents, double clockGHz, const QList<double> &loadAvgs);
    void onMemoryUpdated(const MemorySnapshot &snap);
    void onDiskUsageUpdated(const QList<Disk> &disks);
    void onGpuUpdated(const QList<GpuDevice> &devices);
    void refreshThemeColors();

private:
    void buildLayout();
    void updateScoreDisplay();
    void updateMetricRows();
    void persistGeometry();
    void setSubscribed(bool subscribed);

    // SSO-29038: shared feed — same inputs as the Dashboard tile.
    HealthScoreFeed mHealthFeed;
    bool mSubscribed = false;

    QLabel *mLblScore;
    QLabel *mLblScoreLabel;
    QLabel *mLblCpu;
    QLabel *mLblMem;
    QLabel *mLblDisk;
    QLabel *mLblGpu;
    QLabel *mDotCpu;
    QLabel *mDotMem;
    QLabel *mDotDisk;
    QLabel *mDotGpu;

    int mLastCpuPercent = 0;
    int mLastMemPercent = 0;
    int mLastDiskPercent = 0;
    // SSO-28888: -1 = no GPU / no reading; the row is hidden, never a fake 0%.
    int mLastGpuPercent = -1;
};

#endif // MINI_MONITOR_WINDOW_H
