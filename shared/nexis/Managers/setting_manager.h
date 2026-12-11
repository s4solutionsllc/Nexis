#ifndef SETTING_MANAGER_H
#define SETTING_MANAGER_H

#include <QSettings>
#include <QStandardPaths>
#include <QString>

namespace SettingKeys {
    const QString ThemeName("ThemeName");
    const QString Language("Language");
    const QString DiskName("DiskName");
    const QString StartPage("StartPage");
    const QString CPUAlertPercent("CPUAlertPercent");
    const QString MemoryAlertPercent("MemoryAlertPercent");
    // SSO-27148: sustained-threshold alerts — seconds a metric must stay above
    // its threshold before the tray warning fires (0 = immediately).
    const QString CPUAlertSeconds("CPUAlertSeconds");
    const QString MemoryAlertSeconds("MemoryAlertSeconds");
    const QString TempAlertCelsius("TempAlertCelsius");
    const QString TempAlertSeconds("TempAlertSeconds");
    const QString DiskAlertPercent("DiskAlertPercent");
    const QString AppQuitDialogDontAsk("AppQuitDialogDontAsk");
    const QString AppQuitDialogChoice("AppQuitDialogChoice");
    const QString ColorScheme("ColorScheme");
    const QString DiskAnalyzerTool("DiskAnalyzerTool");
    const QString DiskAnalyzerCustomPath("DiskAnalyzerCustomPath");
    const QString KioskMode("KioskMode");
    const QString TempSensorId("TempSensorId");
    // SSO-29041: per-sensor rename / hide / exclude-from-calculations, keyed by stable sensor id (JSON object).
    const QString SensorPreferences("SensorPreferences");
    const QString FanSensorId("FanSensorId");
    const QString GpuDeviceId("GpuDeviceId");
    const QString BatteryAlertPercent("BatteryAlertPercent");
    const QString BatteryAlertLastHealth("BatteryAlertLastHealth");
    const QString BatteryAlertSnoozedUntil("BatteryAlertSnoozedUntil");
    const QString DiskHealthAlertEnabled("DiskHealthAlertEnabled");
    const QString Schedules("Schedules");
    const QString ReportSchedules("ReportSchedules");
    const QString CleaningNotificationsEnabled("CleaningNotificationsEnabled");
    const QString ThresholdAlertEnabled("ThresholdAlertEnabled");
    const QString ThresholdGB("ThresholdGB");
    const QString SidebarCollapsed("SidebarCollapsed");
    const QString SidebarSectionsCollapsed("SidebarSectionsCollapsed");
    const QString AppFont("AppFont");
    const QString TrayIconStyle("TrayIconStyle");
    const QString DashboardLayout("DashboardLayout");
    const QString MinimizeToTray("MinimizeToTray");
    const QString StartMinimizedToTray("StartMinimizedToTray");
    const QString UpdateAlertEnabled("UpdateAlertEnabled");
    const QString UpdateCheckIntervalMinutes("UpdateCheckIntervalMinutes");
    const QString UpdateLastCount("UpdateLastCount");
    const QString DashboardFooterVisible("DashboardFooterVisible");
    const QString CleanerExclusions("CleanerExclusions");
    const QString CleanerCookieKeepDomains("CleanerCookieKeepDomains");

    // SSO-27098: folders the stale developer-project cleaner searches.
    const QString DevArtifactRoots("DevArtifactRoots");

    // FR-112
    const QString PreCleanSnapshotEnabled("PreCleanSnapshotEnabled");

    // FR-113
    const QString DownloadsAutoCleanEnabled("DownloadsAutoCleanEnabled");
    const QString DownloadsAutoCleanPath("DownloadsAutoCleanPath");
    const QString DownloadsAutoCleanDays("DownloadsAutoCleanDays");

    // FR-114
    const QString CleanerCategoryTrends("CleanerCategoryTrends");

    // FW-12
    const QString CleanerAggressiveProfilesEnabled("CleanerAggressiveProfilesEnabled");

    // FR-116
    const QString ProcessPinnedNames("ProcessPinnedNames");
    const QString ProcessThresholds("ProcessThresholds");

    // FR-121
    const QString TrustedBinderPrefixes("TrustedBinderPrefixes");

    // FR-117
    const QString CpuTuningPersist("CpuTuningPersist");
    const QString CpuTuningTurboOn("CpuTuningTurboOn");
    const QString CpuTuningMinFreqKHz("CpuTuningMinFreqKHz");
    const QString CpuTuningMaxFreqKHz("CpuTuningMaxFreqKHz");

    // FR-120
    const QString WolHostNames("WolHostNames");

    // FR-119
    const QString NetUsageHistory("NetUsageHistory");
    const QString NetCapGB("NetCapGB");
    const QString NetCapAlertEnabled("NetCapAlertEnabled");
    const QString NetCapResetDay("NetCapResetDay");
    const QString NetCapAlertLastPercent("NetCapAlertLastPercent");

    // GH#55 / SSO-355
    const QString WindowGeometry("WindowGeometry");
    const QString WindowState("WindowState");

    // FW-20 (SSO-3748). Retired in SSO-26762 along with the macOS-only
    // NSStatusItem it drove; kept here only as the legacy key name read (and
    // then removed) by SettingManager::applyMenuBarMonitorMigration().
    const QString MenuBarMonitorEnabled("MenuBarMonitorEnabled");

    // SSO-23854, unified cross-platform in SSO-26762: health score + Clean
    // Now in the QSystemTrayIcon menu, off by default on both platforms.
    const QString TrayHealthScoreEnabled("TrayHealthScoreEnabled");

    // SSO-23855
    const QString MiniMonitorVisible("MiniMonitorVisible");
    const QString MiniMonitorGeometry("MiniMonitorGeometry");

    // GH#207 (SSO-8351)
    const QString LaunchInKioskMode("LaunchInKioskMode");
    const QString KioskMonitorName("KioskMonitorName");

    // SSO-10930 / GH#220: persistent CPU/load/memory history logging,
    // off by default (see docs/ARCHITECTURE_REVIEW.md for the hidden-window
    // background-timer exception this enables).
    const QString ResourceHistoryEnabled("ResourceHistoryEnabled");
    const QString ResourceHistoryRetentionDays("ResourceHistoryRetentionDays");

    // SSO-26720: Resources page Live/History switch — last selected mode,
    // remembered across sessions. Live (false) is the default.
    const QString ResourcesHistoryModeActive("ResourcesHistoryModeActive");
}

class SettingManager
{
public:
    static SettingManager *ins();

    QString getConfigPath() const;

    void setLanguage(const QString &value);
    QString getLanguage() const;

    void setThemeName(const QString &value);
    QString getThemeName() const;

    // GH#191: superseded by per-tile layout binding; getter retained for migration.
    void setDiskName(const QString &value);
    QString getDiskName() const;

    void setStartPage(const QString &value);
    QString getStartPage() const;

    // SSO-3388 / audit Q3: legacy installs persisted the localized combo
    // text and the launch path matched it against translated sidebar
    // titles, so a language change silently reset the start page. We now
    // store a stable untranslated id ("dashboard", "uninstaller", ...);
    // this helper migrates whatever the user had in their settings.ini
    // into the canonical id. Unknown values default to "dashboard".
    static QString migrateStartPageId(const QString &storedValue);

    void setCpuAlertPercent(const int value);
    int getCpuAlertPercent() const;

    void setMemoryAlertPercent(const int value);
    int getMemoryAlertPercent() const;
    void setCpuAlertSeconds(const int value);
    int getCpuAlertSeconds() const;
    void setMemoryAlertSeconds(const int value);
    int getMemoryAlertSeconds() const;
    void setTempAlertCelsius(const int value);
    int getTempAlertCelsius() const;
    void setTempAlertSeconds(const int value);
    int getTempAlertSeconds() const;

    void setDiskAlertPercent(const int value);
    int getDiskAlertPercent() const;

    void setAppQuitDialogDontAsk(const bool value);
    bool getAppQuitDialogDontAsk() const;

    void setAppQuitDialogChoice(const QString &value);
    QString getAppQuitDialogChoice() const;

    void setColorScheme(const QString &value);
    QString getColorScheme() const;

    void setDiskAnalyzerTool(const QString &value);
    QString getDiskAnalyzerTool() const;

    void setDiskAnalyzerCustomPath(const QString &value);
    QString getDiskAnalyzerCustomPath() const;

    void setKioskMode(bool value);
    bool getKioskMode() const;

    // GH#191: superseded by per-tile layout binding. Setters are no longer
    // called; getters are retained only to migrate legacy global selections
    // into a tile's binding on first load.
    void setSensorPreferences(const QString &json);
    QString getSensorPreferences() const;
    void setTempSensorId(const QString &value);
    QString getTempSensorId() const;

    // GH#191: superseded by per-tile layout binding.
    void setFanSensorId(const QString &value);
    QString getFanSensorId() const;

    // GH#191: superseded by per-tile layout binding.
    void setGpuDeviceId(const QString &value);
    QString getGpuDeviceId() const;

    void setBatteryAlertPercent(const int value);
    int getBatteryAlertPercent() const;

    void setBatteryAlertLastHealth(const int value);
    int getBatteryAlertLastHealth() const;

    void setBatteryAlertSnoozedUntil(const QString &value);
    QString getBatteryAlertSnoozedUntil() const;

    void setDiskHealthAlertEnabled(bool value);
    bool getDiskHealthAlertEnabled() const;

    void setSchedules(const QString &json);
    QString getSchedules() const;

    void setReportSchedules(const QString &json);
    QString getReportSchedules() const;

    void setCleaningNotificationsEnabled(bool value);
    bool getCleaningNotificationsEnabled() const;

    void setThresholdAlertEnabled(bool value);
    bool getThresholdAlertEnabled() const;

    void setThresholdGB(int value);
    int getThresholdGB() const;

    void setSidebarCollapsed(bool value);
    bool getSidebarCollapsed() const;

    void setSidebarSectionsCollapsed(const QString &json);
    QString getSidebarSectionsCollapsed() const;

    void setAppFont(const QString &value);
    QString getAppFont() const;

    void setTrayIconStyle(const QString &value);
    QString getTrayIconStyle() const;

    void setDashboardLayout(const QString &json);
    QString getDashboardLayout() const;
    void clearDashboardLayout();

    void setMinimizeToTray(bool value);
    bool getMinimizeToTray() const;

    void setStartMinimizedToTray(bool value);
    bool getStartMinimizedToTray() const;

    void setUpdateAlertEnabled(bool value);
    bool getUpdateAlertEnabled() const;

    void setUpdateCheckIntervalMinutes(int value);
    int getUpdateCheckIntervalMinutes() const;

    void setUpdateLastCount(int value);
    int getUpdateLastCount() const;

    void setDashboardFooterVisible(bool value);
    bool getDashboardFooterVisible() const;

    void setCleanerExclusions(const QString &json);
    QString getCleanerExclusions() const;

    // SSO-25782: browser deep-clean cookie keep-list (bare host names).
    void setCleanerCookieKeepDomains(const QStringList &domains);
    QStringList getCleanerCookieKeepDomains() const;

    // SSO-27098: user-chosen search roots for the dev-project artifact cleaner.
    void setDevArtifactRoots(const QStringList &roots);
    QStringList getDevArtifactRoots() const;

    // FR-112
    void setPreCleanSnapshotEnabled(bool value);
    bool getPreCleanSnapshotEnabled() const;

    // FR-113
    void setDownloadsAutoCleanEnabled(bool value);
    bool getDownloadsAutoCleanEnabled() const;
    void setDownloadsAutoCleanPath(const QString &path);
    QString getDownloadsAutoCleanPath() const;
    void setDownloadsAutoCleanDays(int days);
    int getDownloadsAutoCleanDays() const;

    // FR-114
    void setCleanerCategoryTrends(const QString &json);
    QString getCleanerCategoryTrends() const;

    // FW-12
    void setCleanerAggressiveProfilesEnabled(bool value);
    bool getCleanerAggressiveProfilesEnabled() const;

    // FR-116
    void setProcessPinnedNames(const QString &json);
    QString getProcessPinnedNames() const;
    void setProcessThresholds(const QString &json);
    QString getProcessThresholds() const;

    // FR-121
    void setTrustedBinderPrefixes(const QString &json);
    QString getTrustedBinderPrefixes() const;

    // FR-117
    void setCpuTuningPersist(bool value);
    bool getCpuTuningPersist() const;
    void setCpuTuningTurboOn(bool value);
    bool getCpuTuningTurboOn() const;
    void setCpuTuningMinFreqKHz(int value);
    int getCpuTuningMinFreqKHz() const;
    void setCpuTuningMaxFreqKHz(int value);
    int getCpuTuningMaxFreqKHz() const;

    void setWolHostNames(const QString &json);
    QString getWolHostNames() const;

    // FR-119
    void setNetUsageHistory(const QString &json);
    QString getNetUsageHistory() const;
    void setNetCapGB(int gb);
    int getNetCapGB() const;
    void setNetCapAlertEnabled(bool v);
    bool getNetCapAlertEnabled() const;
    void setNetCapResetDay(int day);
    int getNetCapResetDay() const;
    void setNetCapAlertLastPercent(int pct);
    int getNetCapAlertLastPercent() const;

    // GH#55 / SSO-355 — persist main window size/position
    void setWindowGeometry(const QByteArray &value);
    QByteArray getWindowGeometry() const;
    void setWindowState(const QByteArray &value);
    QByteArray getWindowState() const;

    // SSO-23854, unified cross-platform in SSO-26762 — tray health score +
    // Clean Now, off by default. Retired the macOS-only MenuBarMonitorEnabled
    // (FW-20 / SSO-3748) this setting now replaces; see migrateMenuBarMonitorEnabled().
    void setTrayHealthScoreEnabled(bool value);
    bool getTrayHealthScoreEnabled() const;

    // SSO-26762: pure migration decision, exposed statically so the policy
    // is unit-testable without touching disk. legacyEnabled is the retired
    // MenuBarMonitorEnabled value; hasExistingTrayHealthScoreValue is whether
    // the user (or a prior migration) already made an explicit choice for
    // TrayHealthScoreEnabled, which must never be overwritten.
    static bool migrateMenuBarMonitorEnabled(bool legacyEnabled,
                                              bool hasExistingTrayHealthScoreValue,
                                              bool currentTrayHealthScoreEnabled);

    // SSO-23855 — compact always-on-top mini-monitor window, off by default
    void setMiniMonitorVisible(bool value);
    bool getMiniMonitorVisible() const;
    void setMiniMonitorGeometry(const QByteArray &value);
    QByteArray getMiniMonitorGeometry() const;

    // GH#207 (SSO-8351) — launch directly into kiosk mode, optionally on a specific monitor
    void setLaunchInKioskMode(bool value);
    bool getLaunchInKioskMode() const;
    void setKioskMonitorName(const QString &value);
    QString getKioskMonitorName() const;

    // SSO-10930 / GH#220 — off by default; retention choices are 1/7/30 days.
    void setResourceHistoryEnabled(bool value);
    bool getResourceHistoryEnabled() const;
    void setResourceHistoryRetentionDays(int days);
    int getResourceHistoryRetentionDays() const;

    // SSO-26720 — Live/History switch's last selected mode.
    void setResourcesHistoryModeActive(bool value);
    bool getResourcesHistoryModeActive() const;

    // SSO-27150 — key-addressed access for SettingsBundle (settings import /
    // export). Only keys on its allow-list are ever passed through here.
    bool hasValue(const QString &key) const;
    QVariant rawValue(const QString &key) const;
    void setRawValue(const QString &key, const QVariant &value);

private:
    static SettingManager *instance;
    SettingManager();

    // SSO-26762: runs once at construction, migrating the retired
    // MenuBarMonitorEnabled key into TrayHealthScoreEnabled and removing it.
    void applyMenuBarMonitorMigration();

    QSettings *mSettings;
    QString mConfigPath;
};

#endif // SETTING_MANAGER_H
