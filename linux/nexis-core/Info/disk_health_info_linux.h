#ifndef DISK_HEALTH_INFO_LINUX_H
#define DISK_HEALTH_INFO_LINUX_H

#include <Info/disk_health_info.h>

class DiskHealthInfoLinux : public DiskHealthInfo
{
public:
    DiskHealthInfoLinux();

    QList<DriveHealth> collectDriveHealth() override;
    void refreshHealthElevated(const QString &device) override;
    void refreshHealthElevatedBatch(const QStringList &devices,
                                     bool applySetcap,
                                     const QString &smartctlPath) override;

    // Searches PATH, then the sbin directories a normal user's PATH may omit.
    static QString findSmartctl(const QStringList &fallbackDirs = {
        QStringLiteral("/usr/local/sbin"), QStringLiteral("/usr/sbin"), QStringLiteral("/sbin")});
    // Unprivileged sysfs identity of the drive at /sys/block/<name>.
    static QString driveIdentity(const QString &blockPath);
    // An empty smartctlPath marks the drive as smartctlMissing.
    static void readSmartData(DriveHealth &drive, const QString &smartctlPath);
};

#endif // DISK_HEALTH_INFO_LINUX_H
