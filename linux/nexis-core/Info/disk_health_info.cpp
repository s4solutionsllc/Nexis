#include "disk_health_info_linux.h"
#include "udisks2_reader.h"
#include "Utils/command_util.h"
#include "Utils/file_util.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QtEndian>

#include <linux/capability.h>
#include <sys/xattr.h>

namespace {
// WI-21 (SSO-3383, audit M2): pkexec opens a polkit password prompt that
// the user has to interact with — the default 30 s CommandUtil::exec
// timeout races slow password entry and the unlock silently fails. Five
// minutes is plenty for any human-driven prompt while still bounding a
// wedged polkit agent.
constexpr int kSmartElevatedTimeoutMs = 5 * 60 * 1000;

// SSO-3399: device paths come from /sys/block listings, but we still gate the
// pkexec/sh -c batch on a strict allow-list to keep the shell-eval path safe
// against future callers that might pass externally-sourced strings.
bool isSafeDevicePath(const QString &device)
{
    static const QRegularExpression kAllowed(QStringLiteral("^/dev/[A-Za-z0-9]+$"));
    return kAllowed.match(device).hasMatch();
}
} // namespace
DiskHealthInfoLinux::DiskHealthInfoLinux()
{
    mSmartctlPath = findSmartctl();
    mHasSmartctl = !mSmartctlPath.isEmpty();
    // FR-96: discovery is deferred off-thread and triggered after the main
    // window paints (via DataRefreshService::onSlowTick on first start).
}

QString DiskHealthInfoLinux::findSmartctl(const QStringList &fallbackDirs)
{
    const QString onPath = QStandardPaths::findExecutable(QStringLiteral("smartctl"));
    // findExecutable() treats an empty directory list as "search PATH".
    if (!onPath.isEmpty() || fallbackDirs.isEmpty())
        return onPath;
    return QStandardPaths::findExecutable(QStringLiteral("smartctl"), fallbackDirs);
}

QByteArray DiskHealthInfoLinux::readFileCapability(const QString &path)
{
    QByteArray value(64, '\0');
    const ssize_t size = getxattr(QFile::encodeName(path).constData(), "security.capability",
                                  value.data(), value.size());
    value.truncate(size > 0 ? static_cast<int>(size) : 0);
    return value;
}

QString DiskHealthInfoLinux::grantedSmartctlPath(const QString &smartctlPath, const CapabilityReader &read)
{
    const QString realPath = QFileInfo(smartctlPath).canonicalFilePath();
    if (realPath.isEmpty())
        return QString();

    // struct vfs_cap_data: magic_etc, then the permitted mask, both little-endian.
    const QByteArray value = read(realPath);
    if (value.size() < 8 || !(qFromLittleEndian<quint32>(value.constData() + 4) & (1u << CAP_DAC_OVERRIDE)))
        return QString();
    return realPath;
}

QString DiskHealthInfoLinux::driveIdentity(const QString &blockPath)
{
    // diskseq (kernel 5.15+) changes on every attach; the rest covers older kernels.
    QStringList parts;
    for (const char *attribute : {"diskseq", "wwid", "device/wwid", "device/serial", "device/model", "size"})
        parts << FileUtil::readStringFromFile(blockPath + '/' + attribute).trimmed();
    return parts.join(QLatin1Char('|'));
}

void DiskHealthInfoLinux::readSmartData(DriveHealth &drive, const QString &smartctlPath)
{
    if (smartctlPath.isEmpty()) {
        drive.smartctlMissing = true;
        return;
    }

    const ExecResult result = CommandUtil::execWithStatus(smartctlPath, {"-j", "-a", drive.devicePath});
    // Bit 1 set: permission denied
    if (result.exitCode != 0 && (result.exitCode & 2))
        drive.needsElevation = true;
    // Partial data is still worth parsing after a non-zero exit
    if (result.exitCode == 0 || !result.output.isEmpty())
        DiskHealthInfo::parseSmartctlJsonInto(result.output.toUtf8(), drive);
}

void DiskHealthInfoLinux::readDriveHealth(DriveHealth &drive, UDisks2Reader &udisks,
                                          const QString &smartctlPath)
{
    if (!udisks.read(drive)) {
        readSmartData(drive, smartctlPath);

        // SSO-29040: smartctl can run yet return nothing usable (NVMe admin
        // passthrough needs more than cap_sys_rawio/cap_dac_override, and some
        // SATA SSDs expose no attribute table). Offer the existing elevated
        // read, and let deriveHealthVerdict() report Unknown rather than Good.
        if (!smartctlPath.isEmpty() && !drive.hasSmartData()
            && drive.driveType == DriveHealth::NVMe)
            drive.needsElevation = true;
    }
    deriveHealthVerdict(drive);
}

QList<DriveHealth> DiskHealthInfoLinux::collectDriveHealth()
{
    // WI-03: builds into a local list; the UI thread publishes via setDrives().
    // Never touch mDrives here — discovery runs on a QtConcurrent worker and
    // mDrives is read/written by the UI thread (getDrives, refreshHealthElevated*).
    QList<DriveHealth> drives;

    QDir blocks("/sys/block");
    if (!blocks.exists())
        return drives;

    QStringList entries = blocks.entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
    UDisks2Reader udisks(QDBusConnection::systemBus());

    for (const QString &name : entries) {
        QString basePath = QString("/sys/block/%1").arg(name);

        // Only include physical devices (those with a device/ subdirectory)
        if (!QFile::exists(basePath + "/device"))
            continue;

        // Skip loop, ram, and dm- devices
        if (name.startsWith("loop") || name.startsWith("ram") || name.startsWith("dm-"))
            continue;

        DriveHealth drive;
        drive.deviceName = name;
        drive.devicePath = "/dev/" + name;
        drive.instanceId = driveIdentity(basePath);

        // Model from sysfs
        drive.model = FileUtil::readStringFromFile(basePath + "/device/model").trimmed();

        // Size: /sys/block/{name}/size reports 512-byte sectors
        QString sizeStr = FileUtil::readStringFromFile(basePath + "/size").trimmed();
        bool ok = false;
        qint64 sectors = sizeStr.toLongLong(&ok);
        if (ok && sectors > 0)
            drive.sizeBytes = static_cast<quint64>(sectors) * 512;

        // Detect NVMe from name
        bool isNvme = name.startsWith("nvme");

        // Detect SSD vs HDD from rotational flag
        QString rotational = FileUtil::readStringFromFile(basePath + "/queue/rotational").trimmed();
        bool isSsd = (rotational == "0");

        if (isNvme) {
            drive.driveType = DriveHealth::NVMe;
            drive.protocol = QStringLiteral("NVMe");
        } else if (isSsd) {
            drive.driveType = DriveHealth::SATA_SSD;
            drive.protocol = QStringLiteral("SATA");
        } else {
            drive.driveType = DriveHealth::SATA_HDD;
            drive.protocol = QStringLiteral("SATA");
        }

        readDriveHealth(drive, udisks, mSmartctlPath);
        drives.append(drive);
    }

    return drives;
}

void DiskHealthInfoLinux::applyElevatedReading(DriveHealth &drive, const QByteArray &json)
{
    DriveHealth reading = drive;
    if (drive.fromUDisks) {
        // Start from the identity alone, so no UDisks2 field survives the merge.
        reading = DriveHealth();
        reading.devicePath = drive.devicePath;
        reading.deviceName = drive.deviceName;
        reading.model = drive.model;
        reading.instanceId = drive.instanceId;
        reading.sizeBytes = drive.sizeBytes;
        reading.driveType = drive.driveType;
        reading.protocol = drive.protocol;
    }
    parseSmartctlJsonInto(json, reading);
    if (drive.fromUDisks && !reading.hasSmartData())
        return;
    reading.needsElevation = false;
    reading.readTime = QDateTime::currentSecsSinceEpoch();
    deriveHealthVerdict(reading);
    drive = reading;
    retainReading(drive);
}

void DiskHealthInfoLinux::refreshHealthElevatedBatch(const QStringList &devices)
{
    if (!mHasSmartctl || devices.isEmpty())
        return;

    // SSO-3399: drop any device path that does not match /dev/[A-Za-z0-9]+ before
    // interpolating it into the pkexec/sh -c batch — devices currently originate
    // from sysfs, but the allow-list keeps this path safe if a future caller
    // passes externally-sourced strings.
    QStringList safeDevices;
    safeDevices.reserve(devices.size());
    for (const QString &dev : devices) {
        if (isSafeDevicePath(dev))
            safeDevices << dev;
        else
            qWarning() << "disk_health_info: refusing unsafe device path:" << dev;
    }
    if (safeDevices.isEmpty())
        return;

    QString cmd;
    for (int i = 0; i < safeDevices.size(); ++i) {
        if (i > 0) cmd += "; ";
        cmd += QString("smartctl -j -a %1").arg(safeDevices[i]);
    }

    // pkexec/smartctl can block for many seconds — run it without holding
    // the mDrives mutex, then take the lock only to merge results in.
    // WI-21: bump the timeout well past the default 30 s so a slow polkit
    // password entry does not race the wait cap.
    ExecResult result = CommandUtil::execWithStatus("pkexec", {"sh", "-c", cmd},
                                                     QByteArray(), kSmartElevatedTimeoutMs);
    if (!result.ok() && result.output.isEmpty()) {
        qWarning() << "disk_health_info: batch SMART read failed:" << result.error;
        return;
    }

    QList<QByteArray> blocks = DiskHealthInfo::splitSmartctlOutput(result.output);
    QMutexLocker locker(&mDrivesMutex);
    for (int i = 0; i < blocks.size() && i < safeDevices.size(); ++i) {
        for (int j = 0; j < mDrives.size(); ++j) {
            if (mDrives[j].devicePath == safeDevices[i]) {
                applyElevatedReading(mDrives[j], blocks[i]);
                break;
            }
        }
    }
}

void DiskHealthInfoLinux::refreshHealthElevated(const QString &device)
{
    if (!mHasSmartctl)
        return;

    // Run pkexec/smartctl outside the lock (may block for seconds), then
    // take the lock only to merge the parsed result back into mDrives.
    // WI-21: bump the timeout well past the default 30 s so a slow polkit
    // password entry does not race the wait cap.
    ExecResult result = CommandUtil::execWithStatus("pkexec", {"smartctl", "-j", "-a", device},
                                                     QByteArray(), kSmartElevatedTimeoutMs);
    if (!result.ok() && result.output.isEmpty()) {
        qWarning() << "disk_health_info: SMART read failed for" << device << ":" << result.error;
        return;
    }

    QMutexLocker locker(&mDrivesMutex);
    for (int i = 0; i < mDrives.size(); ++i) {
        if (mDrives[i].devicePath == device) {
            applyElevatedReading(mDrives[i], result.output.toUtf8());
            break;
        }
    }
}
