#include "setting_manager.h"

#include <QHash>

SettingManager::SettingManager()
{
    mConfigPath = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    mSettings = new QSettings(QString("%1/settings.ini").arg(mConfigPath), QSettings::IniFormat);
    applyMenuBarMonitorMigration();
}

void SettingManager::applyMenuBarMonitorMigration()
{
    if (!mSettings->contains(SettingKeys::MenuBarMonitorEnabled))
        return;

    const bool legacyEnabled = mSettings->value(SettingKeys::MenuBarMonitorEnabled, false).toBool();
    const bool hasExisting = mSettings->contains(SettingKeys::TrayHealthScoreEnabled);
    const bool current = mSettings->value(SettingKeys::TrayHealthScoreEnabled, false).toBool();

    mSettings->setValue(SettingKeys::TrayHealthScoreEnabled,
                         migrateMenuBarMonitorEnabled(legacyEnabled, hasExisting, current));
    mSettings->remove(SettingKeys::MenuBarMonitorEnabled);
}

bool SettingManager::migrateMenuBarMonitorEnabled(bool legacyEnabled,
                                                   bool hasExistingTrayHealthScoreValue,
                                                   bool currentTrayHealthScoreEnabled)
{
    // An explicit prior choice for TrayHealthScoreEnabled (the user's own,
    // or a previous run's migration) always wins — the legacy key only ever
    // turns the new one on, and only once, never off.
    if (hasExistingTrayHealthScoreValue)
        return currentTrayHealthScoreEnabled;

    return legacyEnabled ? true : currentTrayHealthScoreEnabled;
}

SettingManager *SettingManager::instance = nullptr;

SettingManager* SettingManager::ins()
{
    if (! instance) {
        instance = new SettingManager;
    }
    return instance;
}

QString SettingManager::getConfigPath() const
{
    return mConfigPath;
}

void SettingManager::setLanguage(const QString &value)
{
    mSettings->setValue(SettingKeys::Language, value);
}

QString SettingManager::getLanguage() const
{
    return mSettings->value(SettingKeys::Language, "en").toString();
}

void SettingManager::setThemeName(const QString &value)
{
    mSettings->setValue(SettingKeys::ThemeName, value);
}

QString SettingManager::getThemeName() const
{
    return mSettings->value(SettingKeys::ThemeName, "default").toString();
}

void SettingManager::setDiskName(const QString &value)
{
    mSettings->setValue(SettingKeys::DiskName, value);
}

QString SettingManager::getDiskName() const
{
    return mSettings->value(SettingKeys::DiskName, "").toString();
}

void SettingManager::setStartPage(const QString &value)
{
    mSettings->setValue(SettingKeys::StartPage, value);
}

QString SettingManager::getStartPage() const
{
    return migrateStartPageId(
        mSettings->value(SettingKeys::StartPage, QStringLiteral("dashboard")).toString());
}

QString SettingManager::migrateStartPageId(const QString &storedValue)
{
    // Canonical id set — anything already in this set round-trips
    // unchanged. Keep in sync with the ids assigned to App::PageSlot
    // entries in app.cpp.
    static const QHash<QString, bool> kKnownIds = {
        {QStringLiteral("dashboard"), true},
        {QStringLiteral("hardwareInfo"), true},
        {QStringLiteral("resources"), true},
        {QStringLiteral("networkUsage"), true},
        {QStringLiteral("systemCleaner"), true},
        {QStringLiteral("diskTools"), true},
        {QStringLiteral("search"), true},
        {QStringLiteral("processes"), true},
        {QStringLiteral("services"), true},
        {QStringLiteral("startupApps"), true},
        {QStringLiteral("bootAnalysis"), true},
        {QStringLiteral("uninstaller"), true},
        {QStringLiteral("helpers"), true},
        {QStringLiteral("systemLogs"), true},
        {QStringLiteral("docker"), true},
        {QStringLiteral("aptSourceManager"), true},
        {QStringLiteral("gnomeSettings"), true},
        {QStringLiteral("settings"), true},
    };
    if (kKnownIds.contains(storedValue))
        return storedValue;

    // Legacy mapping: the previous build saved whatever text the combo
    // had selected (always English in the current settings page combo)
    // plus the macOS sidebar tooltip variant "Applications" for the
    // uninstaller page. Map known legacy localized strings back to ids.
    static const QHash<QString, QString> kLegacyTitles = {
        {QStringLiteral("Dashboard"),    QStringLiteral("dashboard")},
        {QStringLiteral("Startup Apps"), QStringLiteral("startupApps")},
        {QStringLiteral("System Cleaner"), QStringLiteral("systemCleaner")},
        {QStringLiteral("Search"),       QStringLiteral("search")},
        {QStringLiteral("Services"),     QStringLiteral("services")},
        {QStringLiteral("Processes"),    QStringLiteral("processes")},
        {QStringLiteral("Helpers"),      QStringLiteral("helpers")},
        {QStringLiteral("Uninstaller"),  QStringLiteral("uninstaller")},
        {QStringLiteral("Applications"), QStringLiteral("uninstaller")},
        {QStringLiteral("Resources"),    QStringLiteral("resources")},
    };
    auto it = kLegacyTitles.constFind(storedValue);
    if (it != kLegacyTitles.constEnd())
        return it.value();

    return QStringLiteral("dashboard");
}

void SettingManager::setCpuAlertPercent(const int value)
{
    mSettings->setValue(SettingKeys::CPUAlertPercent, value);
}

int SettingManager::getCpuAlertPercent() const
{
    return mSettings->value(SettingKeys::CPUAlertPercent, 0).toInt();
}

void SettingManager::setMemoryAlertPercent(const int value)
{
    mSettings->setValue(SettingKeys::MemoryAlertPercent, value);
}

int SettingManager::getMemoryAlertPercent() const
{
    return mSettings->value(SettingKeys::MemoryAlertPercent, 0).toInt();
}

void SettingManager::setCpuAlertSeconds(const int value)
{
    mSettings->setValue(SettingKeys::CPUAlertSeconds, value);
}

int SettingManager::getCpuAlertSeconds() const
{
    return mSettings->value(SettingKeys::CPUAlertSeconds, 30).toInt();
}

void SettingManager::setMemoryAlertSeconds(const int value)
{
    mSettings->setValue(SettingKeys::MemoryAlertSeconds, value);
}

int SettingManager::getMemoryAlertSeconds() const
{
    return mSettings->value(SettingKeys::MemoryAlertSeconds, 30).toInt();
}

void SettingManager::setTempAlertCelsius(const int value)
{
    mSettings->setValue(SettingKeys::TempAlertCelsius, value);
}

int SettingManager::getTempAlertCelsius() const
{
    return mSettings->value(SettingKeys::TempAlertCelsius, 0).toInt();
}

void SettingManager::setTempAlertSeconds(const int value)
{
    mSettings->setValue(SettingKeys::TempAlertSeconds, value);
}

int SettingManager::getTempAlertSeconds() const
{
    return mSettings->value(SettingKeys::TempAlertSeconds, 30).toInt();
}

void SettingManager::setDiskAlertPercent(const int value)
{
    mSettings->setValue(SettingKeys::DiskAlertPercent, value);
}

int SettingManager::getDiskAlertPercent() const
{
    return mSettings->value(SettingKeys::DiskAlertPercent, 0).toInt();
}

void SettingManager::setAppQuitDialogDontAsk(const bool value)
{
    mSettings->setValue(SettingKeys::AppQuitDialogDontAsk, value);
}

bool SettingManager::getAppQuitDialogDontAsk() const
{
    return mSettings->value(SettingKeys::AppQuitDialogDontAsk, false).toBool();
}

void SettingManager::setAppQuitDialogChoice(const QString &value)
{
    mSettings->setValue(SettingKeys::AppQuitDialogChoice, value);
}

QString SettingManager::getAppQuitDialogChoice() const
{
    return mSettings->value(SettingKeys::AppQuitDialogChoice, "close").toString();
}

void SettingManager::setColorScheme(const QString &value)
{
    mSettings->setValue(SettingKeys::ColorScheme, value);
}

QString SettingManager::getColorScheme() const
{
    return mSettings->value(SettingKeys::ColorScheme, "auto").toString();
}

void SettingManager::setDiskAnalyzerTool(const QString &value)
{
    mSettings->setValue(SettingKeys::DiskAnalyzerTool, value);
}

QString SettingManager::getDiskAnalyzerTool() const
{
    return mSettings->value(SettingKeys::DiskAnalyzerTool, "auto").toString();
}

void SettingManager::setDiskAnalyzerCustomPath(const QString &value)
{
    mSettings->setValue(SettingKeys::DiskAnalyzerCustomPath, value);
}

QString SettingManager::getDiskAnalyzerCustomPath() const
{
    return mSettings->value(SettingKeys::DiskAnalyzerCustomPath, "").toString();
}

void SettingManager::setKioskMode(bool value)
{
    mSettings->setValue(SettingKeys::KioskMode, value);
}

bool SettingManager::getKioskMode() const
{
    return mSettings->value(SettingKeys::KioskMode, false).toBool();
}

void SettingManager::setSensorPreferences(const QString &json)
{
    mSettings->setValue(SettingKeys::SensorPreferences, json);
}

QString SettingManager::getSensorPreferences() const
{
    return mSettings->value(SettingKeys::SensorPreferences, "{}").toString();
}

void SettingManager::setTempSensorId(const QString &value)
{
    mSettings->setValue(SettingKeys::TempSensorId, value);
}

QString SettingManager::getTempSensorId() const
{
    return mSettings->value(SettingKeys::TempSensorId, "").toString();
}

void SettingManager::setFanSensorId(const QString &value)
{
    mSettings->setValue(SettingKeys::FanSensorId, value);
}

QString SettingManager::getFanSensorId() const
{
    return mSettings->value(SettingKeys::FanSensorId).toString();
}

void SettingManager::setGpuDeviceId(const QString &value)
{
    mSettings->setValue(SettingKeys::GpuDeviceId, value);
}

QString SettingManager::getGpuDeviceId() const
{
    return mSettings->value(SettingKeys::GpuDeviceId, "").toString();
}

void SettingManager::setBatteryAlertPercent(const int value)
{
    mSettings->setValue(SettingKeys::BatteryAlertPercent, value);
}

int SettingManager::getBatteryAlertPercent() const
{
    return mSettings->value(SettingKeys::BatteryAlertPercent, 0).toInt();
}

void SettingManager::setBatteryAlertLastHealth(const int value)
{
    mSettings->setValue(SettingKeys::BatteryAlertLastHealth, value);
}

int SettingManager::getBatteryAlertLastHealth() const
{
    return mSettings->value(SettingKeys::BatteryAlertLastHealth, 0).toInt();
}

void SettingManager::setBatteryAlertSnoozedUntil(const QString &value)
{
    mSettings->setValue(SettingKeys::BatteryAlertSnoozedUntil, value);
}

QString SettingManager::getBatteryAlertSnoozedUntil() const
{
    return mSettings->value(SettingKeys::BatteryAlertSnoozedUntil, "").toString();
}

void SettingManager::setDiskHealthAlertEnabled(bool value)
{
    mSettings->setValue(SettingKeys::DiskHealthAlertEnabled, value);
}

bool SettingManager::getDiskHealthAlertEnabled() const
{
    return mSettings->value(SettingKeys::DiskHealthAlertEnabled, true).toBool();
}

void SettingManager::setSchedules(const QString &json)
{
    mSettings->setValue(SettingKeys::Schedules, json);
}

QString SettingManager::getSchedules() const
{
    return mSettings->value(SettingKeys::Schedules, "[]").toString();
}

void SettingManager::setReportSchedules(const QString &json)
{
    mSettings->setValue(SettingKeys::ReportSchedules, json);
}

QString SettingManager::getReportSchedules() const
{
    return mSettings->value(SettingKeys::ReportSchedules, "[]").toString();
}

void SettingManager::setCleaningNotificationsEnabled(bool value)
{
    mSettings->setValue(SettingKeys::CleaningNotificationsEnabled, value);
}

bool SettingManager::getCleaningNotificationsEnabled() const
{
    return mSettings->value(SettingKeys::CleaningNotificationsEnabled, true).toBool();
}

void SettingManager::setThresholdAlertEnabled(bool value)
{
    mSettings->setValue(SettingKeys::ThresholdAlertEnabled, value);
}

bool SettingManager::getThresholdAlertEnabled() const
{
    return mSettings->value(SettingKeys::ThresholdAlertEnabled, false).toBool();
}

void SettingManager::setThresholdGB(int value)
{
    mSettings->setValue(SettingKeys::ThresholdGB, value);
}

int SettingManager::getThresholdGB() const
{
    return mSettings->value(SettingKeys::ThresholdGB, 5).toInt();
}

void SettingManager::setSidebarCollapsed(bool value)
{
    mSettings->setValue(SettingKeys::SidebarCollapsed, value);
}

bool SettingManager::getSidebarCollapsed() const
{
    return mSettings->value(SettingKeys::SidebarCollapsed, false).toBool();
}

void SettingManager::setSidebarSectionsCollapsed(const QString &json)
{
    mSettings->setValue(SettingKeys::SidebarSectionsCollapsed, json);
}

QString SettingManager::getSidebarSectionsCollapsed() const
{
    return mSettings->value(SettingKeys::SidebarSectionsCollapsed, "").toString();
}

void SettingManager::setAppFont(const QString &value)
{
    mSettings->setValue(SettingKeys::AppFont, value);
}

QString SettingManager::getAppFont() const
{
    return mSettings->value(SettingKeys::AppFont, "Inter").toString();
}

void SettingManager::setTrayIconStyle(const QString &value)
{
    mSettings->setValue(SettingKeys::TrayIconStyle, value);
}

QString SettingManager::getTrayIconStyle() const
{
    return mSettings->value(SettingKeys::TrayIconStyle, "color").toString();
}

void SettingManager::setDashboardLayout(const QString &json)
{
    mSettings->setValue(SettingKeys::DashboardLayout, json);
}

QString SettingManager::getDashboardLayout() const
{
    return mSettings->value(SettingKeys::DashboardLayout, "").toString();
}

void SettingManager::clearDashboardLayout()
{
    mSettings->remove(SettingKeys::DashboardLayout);
}

void SettingManager::setMinimizeToTray(bool value)
{
    mSettings->setValue(SettingKeys::MinimizeToTray, value);
}

bool SettingManager::getMinimizeToTray() const
{
    return mSettings->value(SettingKeys::MinimizeToTray, false).toBool();
}

void SettingManager::setStartMinimizedToTray(bool value)
{
    mSettings->setValue(SettingKeys::StartMinimizedToTray, value);
}

bool SettingManager::getStartMinimizedToTray() const
{
    return mSettings->value(SettingKeys::StartMinimizedToTray, false).toBool();
}

void SettingManager::setUpdateAlertEnabled(bool value)
{
    mSettings->setValue(SettingKeys::UpdateAlertEnabled, value);
}

bool SettingManager::getUpdateAlertEnabled() const
{
    return mSettings->value(SettingKeys::UpdateAlertEnabled, true).toBool();
}

void SettingManager::setUpdateCheckIntervalMinutes(int value)
{
    mSettings->setValue(SettingKeys::UpdateCheckIntervalMinutes, value);
}

int SettingManager::getUpdateCheckIntervalMinutes() const
{
    return mSettings->value(SettingKeys::UpdateCheckIntervalMinutes, 60).toInt();
}

void SettingManager::setUpdateLastCount(int value)
{
    mSettings->setValue(SettingKeys::UpdateLastCount, value);
}

int SettingManager::getUpdateLastCount() const
{
    return mSettings->value(SettingKeys::UpdateLastCount, 0).toInt();
}

void SettingManager::setDashboardFooterVisible(bool value)
{
    mSettings->setValue(SettingKeys::DashboardFooterVisible, value);
}

bool SettingManager::getDashboardFooterVisible() const
{
    return mSettings->value(SettingKeys::DashboardFooterVisible, true).toBool();
}

void SettingManager::setCleanerExclusions(const QString &json)
{
    mSettings->setValue(SettingKeys::CleanerExclusions, json);
}

QString SettingManager::getCleanerExclusions() const
{
    return mSettings->value(SettingKeys::CleanerExclusions, "[]").toString();
}

void SettingManager::setCleanerCookieKeepDomains(const QStringList &domains)
{
    mSettings->setValue(SettingKeys::CleanerCookieKeepDomains, domains);
}

QStringList SettingManager::getCleanerCookieKeepDomains() const
{
    return mSettings->value(SettingKeys::CleanerCookieKeepDomains).toStringList();
}

void SettingManager::setDevArtifactRoots(const QStringList &roots)
{
    mSettings->setValue(SettingKeys::DevArtifactRoots, roots);
}

QStringList SettingManager::getDevArtifactRoots() const
{
    return mSettings->value(SettingKeys::DevArtifactRoots).toStringList();
}

// FR-112
void SettingManager::setPreCleanSnapshotEnabled(bool value)
{
    mSettings->setValue(SettingKeys::PreCleanSnapshotEnabled, value);
}

bool SettingManager::getPreCleanSnapshotEnabled() const
{
    return mSettings->value(SettingKeys::PreCleanSnapshotEnabled, false).toBool();
}

// FR-113
void SettingManager::setDownloadsAutoCleanEnabled(bool value)
{
    mSettings->setValue(SettingKeys::DownloadsAutoCleanEnabled, value);
}

bool SettingManager::getDownloadsAutoCleanEnabled() const
{
    return mSettings->value(SettingKeys::DownloadsAutoCleanEnabled, false).toBool();
}

void SettingManager::setDownloadsAutoCleanPath(const QString &path)
{
    mSettings->setValue(SettingKeys::DownloadsAutoCleanPath, path);
}

QString SettingManager::getDownloadsAutoCleanPath() const
{
    const QString fallback = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    return mSettings->value(SettingKeys::DownloadsAutoCleanPath, fallback).toString();
}

void SettingManager::setDownloadsAutoCleanDays(int days)
{
    mSettings->setValue(SettingKeys::DownloadsAutoCleanDays, days);
}

int SettingManager::getDownloadsAutoCleanDays() const
{
    return mSettings->value(SettingKeys::DownloadsAutoCleanDays, 30).toInt();
}

// FR-114
void SettingManager::setCleanerCategoryTrends(const QString &json)
{
    mSettings->setValue(SettingKeys::CleanerCategoryTrends, json);
}

QString SettingManager::getCleanerCategoryTrends() const
{
    return mSettings->value(SettingKeys::CleanerCategoryTrends, "{}").toString();
}

// FW-12
void SettingManager::setCleanerAggressiveProfilesEnabled(bool value)
{
    mSettings->setValue(SettingKeys::CleanerAggressiveProfilesEnabled, value);
}

bool SettingManager::getCleanerAggressiveProfilesEnabled() const
{
    return mSettings->value(SettingKeys::CleanerAggressiveProfilesEnabled, false).toBool();
}

// FR-116
void SettingManager::setProcessPinnedNames(const QString &json)
{
    mSettings->setValue(SettingKeys::ProcessPinnedNames, json);
}

QString SettingManager::getProcessPinnedNames() const
{
    return mSettings->value(SettingKeys::ProcessPinnedNames, "[]").toString();
}

void SettingManager::setProcessThresholds(const QString &json)
{
    mSettings->setValue(SettingKeys::ProcessThresholds, json);
}

QString SettingManager::getProcessThresholds() const
{
    return mSettings->value(SettingKeys::ProcessThresholds, "[]").toString();
}

// FR-121
void SettingManager::setTrustedBinderPrefixes(const QString &json)
{
    mSettings->setValue(SettingKeys::TrustedBinderPrefixes, json);
}

QString SettingManager::getTrustedBinderPrefixes() const
{
    return mSettings->value(SettingKeys::TrustedBinderPrefixes, "[]").toString();
}

// FR-117
void SettingManager::setCpuTuningPersist(bool value)
{
    mSettings->setValue(SettingKeys::CpuTuningPersist, value);
}

bool SettingManager::getCpuTuningPersist() const
{
    return mSettings->value(SettingKeys::CpuTuningPersist, false).toBool();
}

void SettingManager::setCpuTuningTurboOn(bool value)
{
    mSettings->setValue(SettingKeys::CpuTuningTurboOn, value);
}

bool SettingManager::getCpuTuningTurboOn() const
{
    return mSettings->value(SettingKeys::CpuTuningTurboOn, true).toBool();
}

void SettingManager::setCpuTuningMinFreqKHz(int value)
{
    mSettings->setValue(SettingKeys::CpuTuningMinFreqKHz, value);
}

int SettingManager::getCpuTuningMinFreqKHz() const
{
    return mSettings->value(SettingKeys::CpuTuningMinFreqKHz, 0).toInt();
}

void SettingManager::setCpuTuningMaxFreqKHz(int value)
{
    mSettings->setValue(SettingKeys::CpuTuningMaxFreqKHz, value);
}

int SettingManager::getCpuTuningMaxFreqKHz() const
{
    return mSettings->value(SettingKeys::CpuTuningMaxFreqKHz, 0).toInt();
}

void SettingManager::setWolHostNames(const QString &json)
{
    mSettings->setValue(SettingKeys::WolHostNames, json);
}

QString SettingManager::getWolHostNames() const
{
    return mSettings->value(SettingKeys::WolHostNames, QStringLiteral("{}")).toString();
}

// FR-119
void SettingManager::setNetUsageHistory(const QString &json)
{
    mSettings->setValue(SettingKeys::NetUsageHistory, json);
}

QString SettingManager::getNetUsageHistory() const
{
    return mSettings->value(SettingKeys::NetUsageHistory, QStringLiteral("{}")).toString();
}

void SettingManager::setNetCapGB(int gb)
{
    mSettings->setValue(SettingKeys::NetCapGB, gb);
}

int SettingManager::getNetCapGB() const
{
    return mSettings->value(SettingKeys::NetCapGB, 0).toInt();
}

void SettingManager::setNetCapAlertEnabled(bool v)
{
    mSettings->setValue(SettingKeys::NetCapAlertEnabled, v);
}

bool SettingManager::getNetCapAlertEnabled() const
{
    return mSettings->value(SettingKeys::NetCapAlertEnabled, true).toBool();
}

void SettingManager::setNetCapResetDay(int day)
{
    mSettings->setValue(SettingKeys::NetCapResetDay, day);
}

int SettingManager::getNetCapResetDay() const
{
    return mSettings->value(SettingKeys::NetCapResetDay, 1).toInt();
}

void SettingManager::setNetCapAlertLastPercent(int pct)
{
    mSettings->setValue(SettingKeys::NetCapAlertLastPercent, pct);
}

int SettingManager::getNetCapAlertLastPercent() const
{
    return mSettings->value(SettingKeys::NetCapAlertLastPercent, 0).toInt();
}

void SettingManager::setWindowGeometry(const QByteArray &value)
{
    mSettings->setValue(SettingKeys::WindowGeometry, value);
}

QByteArray SettingManager::getWindowGeometry() const
{
    return mSettings->value(SettingKeys::WindowGeometry).toByteArray();
}

void SettingManager::setWindowState(const QByteArray &value)
{
    mSettings->setValue(SettingKeys::WindowState, value);
}

QByteArray SettingManager::getWindowState() const
{
    return mSettings->value(SettingKeys::WindowState).toByteArray();
}

void SettingManager::setTrayHealthScoreEnabled(bool value)
{
    mSettings->setValue(SettingKeys::TrayHealthScoreEnabled, value);
}

bool SettingManager::getTrayHealthScoreEnabled() const
{
    return mSettings->value(SettingKeys::TrayHealthScoreEnabled, false).toBool();
}

void SettingManager::setMiniMonitorVisible(bool value)
{
    mSettings->setValue(SettingKeys::MiniMonitorVisible, value);
}

bool SettingManager::getMiniMonitorVisible() const
{
    return mSettings->value(SettingKeys::MiniMonitorVisible, false).toBool();
}

void SettingManager::setMiniMonitorGeometry(const QByteArray &value)
{
    mSettings->setValue(SettingKeys::MiniMonitorGeometry, value);
}

QByteArray SettingManager::getMiniMonitorGeometry() const
{
    return mSettings->value(SettingKeys::MiniMonitorGeometry).toByteArray();
}

void SettingManager::setLaunchInKioskMode(bool value)
{
    mSettings->setValue(SettingKeys::LaunchInKioskMode, value);
}

bool SettingManager::getLaunchInKioskMode() const
{
    return mSettings->value(SettingKeys::LaunchInKioskMode, false).toBool();
}

void SettingManager::setKioskMonitorName(const QString &value)
{
    mSettings->setValue(SettingKeys::KioskMonitorName, value);
}

QString SettingManager::getKioskMonitorName() const
{
    return mSettings->value(SettingKeys::KioskMonitorName, "").toString();
}

void SettingManager::setResourceHistoryEnabled(bool value)
{
    mSettings->setValue(SettingKeys::ResourceHistoryEnabled, value);
}

bool SettingManager::getResourceHistoryEnabled() const
{
    return mSettings->value(SettingKeys::ResourceHistoryEnabled, false).toBool();
}

void SettingManager::setResourceHistoryRetentionDays(int days)
{
    mSettings->setValue(SettingKeys::ResourceHistoryRetentionDays, days);
}

int SettingManager::getResourceHistoryRetentionDays() const
{
    return mSettings->value(SettingKeys::ResourceHistoryRetentionDays, 7).toInt();
}

void SettingManager::setResourcesHistoryModeActive(bool value)
{
    mSettings->setValue(SettingKeys::ResourcesHistoryModeActive, value);
}

bool SettingManager::getResourcesHistoryModeActive() const
{
    return mSettings->value(SettingKeys::ResourcesHistoryModeActive, false).toBool();
}

bool SettingManager::hasValue(const QString &key) const
{
    return mSettings->contains(key);
}

QVariant SettingManager::rawValue(const QString &key) const
{
    return mSettings->value(key);
}

void SettingManager::setRawValue(const QString &key, const QVariant &value)
{
    mSettings->setValue(key, value);
}
