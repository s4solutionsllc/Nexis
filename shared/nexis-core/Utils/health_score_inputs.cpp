#include "health_score_inputs.h"

#include <Info/memory_info.h>
#include <Info/disk_info.h>
#include <Info/disk_health_info.h>

#include <QtGlobal>

int HealthScoreInputs::cpuScore(int coreCount, double load1MinAvg)
{
    if (coreCount <= 0 || load1MinAvg <= 0)
        return 100;
    double ratio = load1MinAvg / coreCount;
    return qBound(0, qRound(100.0 * (1.0 - ratio)), 100);
}

int HealthScoreInputs::memoryScore(const MemorySnapshot &snap)
{
    if (snap.total == 0)
        return 100;
    return qBound(0, 100 - (int)(100.0 * snap.used / snap.total), 100);
}

int HealthScoreInputs::filesystemScore(quint64 size, quint64 used)
{
    if (size == 0)
        return 100;
    const double usedPercent = 100.0 * static_cast<double>(used) / static_cast<double>(size);
    if (usedPercent <= kDiskFullnessOkPercent)
        return 100;
    if (usedPercent >= kDiskFullnessCriticalPercent)
        return 0;
    const double span = kDiskFullnessCriticalPercent - kDiskFullnessOkPercent;
    return qBound(0, qRound(100.0 * (kDiskFullnessCriticalPercent - usedPercent) / span), 100);
}

int HealthScoreInputs::diskScore(const QList<Disk> &disks)
{
    // GH/SSO-29039: a filesystem's fullness only matters as it nears full, and
    // the worst filesystem decides the score (a nearly full root must not be
    // averaged away by large, roomy data volumes).
    int worst = 100;
    for (const Disk &d : disks) {
        // GH#648: read-only images (disc, DMG, AppImage mount) are always 100% full.
        // "/" always counts: macOS mounts it read-only.
        if (d.size == 0 || (d.readOnly && d.rootPath != QLatin1String("/"))) continue;
        worst = qMin(worst, filesystemScore(d.size, d.used));
    }
    return worst;
}

int HealthScoreInputs::tempScore(double tempC)
{
    if (tempC >= 100.0)
        return 0;
    if (tempC > 60.0)
        return qBound(0, qRound(100.0 * (100.0 - tempC) / 40.0), 100);
    return 100;
}

int HealthScoreInputs::batteryScore(int healthPercent)
{
    return qBound(0, healthPercent, 100);
}

int HealthScoreInputs::smartScore(const QList<DriveHealth> &drives)
{
    int worst = 100;
    for (const DriveHealth &d : drives) {
        // SSO-29040: a drive whose SMART data couldn't be read is Unknown and
        // doesn't contribute — it must not score as healthy.
        if (!d.hasSmartData())
            continue;
        if (!d.smartPassed)
            worst = 0;
        else if (d.healthPercent >= 0 && d.healthPercent < 50)
            worst = qMin(worst, 50);
        else if (d.healthPercent >= 0)
            worst = qMin(worst, d.healthPercent);
    }
    return worst;
}
