#ifndef SIGNAL_MAPPER_H
#define SIGNAL_MAPPER_H

#include <QObject>

class SignalMapper : public QObject
{
    Q_OBJECT

public:
    static SignalMapper *ins();

signals:
    void sigChangedAppTheme();
    void sigUninstallStarted();
    void sigUninstallFinished();
    void sigKioskToggleRequested();
    void sigKioskModeChanged(bool enabled);
    void sigAppVisibilityChanged(bool visible);
    // FR-105: emitted when the main window gains/loses focus (QEvent::WindowActivate
    // / WindowDeactivate). Used by DataRefreshService to downshift cadence when
    // the user is working in another app.
    void sigAppFocusChanged(bool focused);
    // Payload is the stable PageSlot id (e.g. "systemCleaner"), not a title.
    void sigNavigateToPage(const QString &pageId);
    void sigCleanableSizeChanged(quint64 bytes);
    void sigDashboardFooterChanged(bool visible);
    void sigTrayHealthScoreToggled(bool enabled);
    void sigMiniMonitorToggled(bool visible);
    // SSO-10930 / GH#220: persistent resource-history logging on/off.
    void sigResourceHistoryToggled(bool enabled);
    // SSO-27148: a CPU/memory/temperature alert threshold or duration changed.
    void sigResourceAlertsChanged();
    // SSO-29041: a sensor was renamed, hidden/shown or (de)selected for calculations.
    void sigChangedSensorPrefs();

private:
    static SignalMapper *instance;

};

#endif // SIGNAL_MAPPER_H
