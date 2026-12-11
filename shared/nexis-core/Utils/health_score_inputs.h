#ifndef HEALTH_SCORE_INPUTS_H
#define HEALTH_SCORE_INPUTS_H

#include "nexis-core_global.h"

#include <QList>

struct MemorySnapshot;
struct Disk;

// SSO-23854: the CPU/memory/disk score formulas that feed HealthScoreCalculator
// were duplicated between DashboardPage (shared/nexis/Pages/Dashboard) and the
// macOS-only MenuBarMonitor (now retired, SSO-26762) so the Dashboard tile and
// the macOS menu-bar surface agreed. Extracted here so the cross-platform tray
// surface (TrayHealthMonitor) is a caller of the same formulas rather than a copy.
class NEXISCORESHARED_EXPORT HealthScoreInputs
{
public:
    static int cpuScore(int coreCount, double load1MinAvg);
    static int memoryScore(const MemorySnapshot &snap);

    // SSO-29039: per-filesystem disk curve. Full score up to kDiskFullnessOkPercent
    // used, falling linearly to 0 at kDiskFullnessCriticalPercent.
    static constexpr double kDiskFullnessOkPercent = 80.0;
    static constexpr double kDiskFullnessCriticalPercent = 98.0;
    static int filesystemScore(quint64 size, quint64 used);

    // Worst-of aggregation across mounted filesystems (zero-size entries skipped;
    // 100 when there are none).
    static int diskScore(const QList<Disk> &disks);
};

#endif // HEALTH_SCORE_INPUTS_H
