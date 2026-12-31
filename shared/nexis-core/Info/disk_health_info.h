#ifndef DISK_HEALTH_INFO_H
#define DISK_HEALTH_INFO_H

#include <QHash>
#include <QList>
#include <QMutex>
#include <QString>
#include <QStringList>
#include "nexis-core_global.h"

struct SmartAttribute {
    int     id        = -1;
    QString name;
    int     value     = -1;      // normalized (0-253, higher is better)
    int     worst     = -1;
    int     threshold = -1;
    qint64  rawValue  = -1;
    QString status;              // "ok", "warning", "failing"
};

struct DriveHealth {
    // Identity
    QString devicePath;          // "/dev/disk0" or "/dev/nvme0n1"
    QString deviceName;          // "disk0" or "nvme0n1"
    QString model;
    QString serial;
    QString firmware;
    QString instanceId;          // tells apart drives that reuse devicePath (Linux)
    quint64 sizeBytes = 0;

    // Drive type
    enum DriveType { Unknown, NVMe, SATA_SSD, SATA_HDD };
    DriveType driveType = Unknown;
    QString protocol;            // "NVMe", "SATA", "Apple Fabric", "USB"

    // Health summary
    int     healthPercent  = -1; // 0-100, derived from SMART data (-1 = unavailable)
    QString healthVerdict;       // "Good", "Caution", "Critical", "Unknown"
    bool    smartPassed    = true;   // only meaningful when smartStatusKnown (or other SMART data present)
    bool    smartStatusKnown = false; // true once an overall pass/fail result was actually read
    bool    needsElevation = false;
    bool    smartctlMissing = false; // no smartctl binary, so nothing was asked of the drive

    // Unix seconds the data was read: set for UDisks2 and Unlock readings, else -1.
    qint64  readTime = -1;
    bool    fromUDisks = false;

    // Common metrics
    double  temperatureCelsius = -1.0;
    int     powerOnHours       = -1;
    int     powerCycles        = -1;

    // NVMe-specific
    int     percentageUsed          = -1;   // 0-100+ (endurance consumed)
    int     availableSpare          = -1;   // 0-100
    int     availableSpareThreshold = -1;
    int     criticalWarning         = -1;   // bitmask
    int     unsafeShutdowns         = -1;
    int     mediaErrors             = -1;
    qint64  dataUnitsRead           = -1;   // units of 512KB * 1000
    qint64  dataUnitsWritten        = -1;

    // SATA-specific (key attributes)
    int     reallocatedSectors   = -1;      // ID 5
    int     pendingSectors       = -1;      // ID 197
    int     uncorrectableSectors = -1;      // ID 198
    int     reallocatedEvents    = -1;      // ID 196
    int     wearLevelingCount    = -1;      // ID 177 (normalized)

    // Full attribute table (for future detailed view)
    QList<SmartAttribute> allAttributes;

    // SSO-29040: true only when real health-bearing SMART data was read
    // (an overall pass/fail, a failing flag, an attribute table or an NVMe
    // health-log field). An unreadable drive must not be reported as healthy.
    bool hasSmartData() const
    {
        return smartStatusKnown || !smartPassed || healthPercent >= 0 || !allAttributes.isEmpty() ||
               percentageUsed >= 0 || availableSpare >= 0 || criticalWarning >= 0 ||
               mediaErrors >= 0 || wearLevelingCount >= 0 || reallocatedSectors >= 0 ||
               pendingSectors >= 0 || uncorrectableSectors >= 0 || powerOnHours >= 0;
    }
};

class NEXISCORESHARED_EXPORT DiskHealthInfo
{
public:
    virtual ~DiskHealthInfo() = default;

    QList<DriveHealth> getDrives() const;
    bool hasDrives() const;
    bool hasSmartctl() const;
    // Real path of a smartctl still carrying the permanent-access grant that
    // Nexis used to offer (GH#649), else empty. Linux only.
    virtual QString permanentAccessPath() const { return QString(); }

    // WI-03: thread-safe publish pair, mirrors DiskInfo::collectDiskInfo() /
    // setDisks(). collectDriveHealth() runs the smartctl fork into a local
    // QList<DriveHealth> without touching mDrives — safe to call from a
    // QtConcurrent worker. setDrives() assigns the cache; intended UI-thread
    // (DataRefreshService hops via QMetaObject::invokeMethod), but the QMutex
    // below makes any concurrent accessor pattern safe as a defence in depth.
    virtual QList<DriveHealth> collectDriveHealth() = 0;
    void setDrives(QList<DriveHealth> newDrives);

    // Elevated refresh paths mutate mDrives in place. Triggered by user clicks
    // on the Hardware Info page (UI thread); implementations must take
    // mDrivesMutex around any mDrives access to coordinate with setDrives().
    virtual void refreshHealthElevated(const QString &device) = 0;
    virtual void refreshHealthElevatedBatch(const QStringList &devices) = 0;

    // Public for testability (FR-36). Operates purely on the DriveHealth struct.
    static void parseSmartctlJsonInto(const QByteArray &json, DriveHealth &drive);
    static void deriveHealthVerdict(DriveHealth &drive);
    static QList<QByteArray> splitSmartctlOutput(const QString &output);

protected:
    // GH#649: keeps an elevated or UDisks2 reading for the session, so that
    // setDrives() can restore it over an empty or older background read.
    // Caller holds mDrivesMutex.
    void retainReading(const DriveHealth &drive);

    QList<DriveHealth> mDrives;
    // WI-03 (audit H3): guards every read/write of mDrives. The worker-thread
    // race (concurrent discoverDrives() clear+append vs UI-thread getDrives()
    // copy) was UB before this mutex was introduced.
    mutable QMutex mDrivesMutex;
    bool mHasSmartctl = false;
    QString mSmartctlPath;   // set once in the Linux constructor

private:
    QHash<QString, DriveHealth> mRetained; // by devicePath
};

#endif // DISK_HEALTH_INFO_H
