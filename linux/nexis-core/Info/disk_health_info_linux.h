#ifndef DISK_HEALTH_INFO_LINUX_H
#define DISK_HEALTH_INFO_LINUX_H

#include <Info/disk_health_info.h>
#include <functional>

class UDisks2Reader;

class DiskHealthInfoLinux : public DiskHealthInfo
{
public:
    DiskHealthInfoLinux();

    QList<DriveHealth> collectDriveHealth() override;
    void refreshHealthElevated(const QString &device) override;
    void refreshHealthElevatedBatch(const QStringList &devices) override;
    QString permanentAccessPath() const override { return grantedSmartctlPath(mSmartctlPath); }

    // Searches PATH, then the sbin directories a normal user's PATH may omit.
    static QString findSmartctl(const QStringList &fallbackDirs = {
        QStringLiteral("/usr/local/sbin"), QStringLiteral("/usr/sbin"), QStringLiteral("/sbin")});
    using CapabilityReader = std::function<QByteArray(const QString &)>;
    // Raw security.capability attribute; readable without root.
    static QByteArray readFileCapability(const QString &path);
    // Real path of smartctlPath if its file capabilities include cap_dac_override.
    static QString grantedSmartctlPath(const QString &smartctlPath,
                                       const CapabilityReader &read = readFileCapability);
    // Unprivileged sysfs identity of the drive at /sys/block/<name>.
    static QString driveIdentity(const QString &blockPath);
    // An empty smartctlPath marks the drive as smartctlMissing.
    static void readSmartData(DriveHealth &drive, const QString &smartctlPath);
    // UDisks2's reading if it has one, else the unelevated smartctl one.
    static void readDriveHealth(DriveHealth &drive, UDisks2Reader &udisks,
                                const QString &smartctlPath);

private:
    // Merges one drive's Unlock output into mDrives. Caller holds mDrivesMutex.
    void applyElevatedReading(DriveHealth &drive, const QByteArray &json);
};

#endif // DISK_HEALTH_INFO_LINUX_H
