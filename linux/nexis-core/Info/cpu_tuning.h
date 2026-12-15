#ifndef CPU_TUNING_H
#define CPU_TUNING_H

#include <QList>
#include <QString>

#include "nexis-core_global.h"

// FR-117: per-core + whole-CPU tuning on Linux. Reads /sys/devices/system/cpu
// cpufreq + intel_pstate sysfs files, writes them via pkexec. All functions
// are synchronous; callers are expected to invoke from a worker thread.
namespace CpuTuning {

enum class Turbo { On, Off, Unsupported };

struct NEXISCORESHARED_EXPORT CoreSnapshot {
    int     index        = -1;       // cpuN index
    QString governor;                 // e.g. "performance"
    quint64 scalingMinKHz = 0;
    quint64 scalingMaxKHz = 0;
    quint64 cpuinfoMinKHz = 0;        // hardware floor
    quint64 cpuinfoMaxKHz = 0;        // hardware ceiling
};

struct NEXISCORESHARED_EXPORT Snapshot {
    bool                available = false;   // cpufreq visible at all
    Turbo               turbo     = Turbo::Unsupported;
    QString             scalingDriver;       // e.g. "intel_pstate", "amd-pstate"
    QStringList         availableGovernors;
    QList<CoreSnapshot> cores;               // one entry per online cpuN
};

// Read everything in one shot. Never throws — unreadable paths are simply
// absent from the returned snapshot.
NEXISCORESHARED_EXPORT Snapshot readSnapshot();

// Write ALL online CPUs' scaling_min_freq / scaling_max_freq in one pkexec
// call. Returns true on read-back verification.
NEXISCORESHARED_EXPORT bool writeFreqRange(quint64 minKHz, quint64 maxKHz);

// Set turbo boost on/off for the appropriate backend. No-op + returns false
// when Turbo::Unsupported was detected.
NEXISCORESHARED_EXPORT bool writeTurbo(bool on);

// Set the governor for a specific cpuN, or -1 for all online cores. Batches
// multi-cpu writes into a single pkexec.
NEXISCORESHARED_EXPORT bool writeGovernor(int cpuIndex, const QString &governor);

// Write all per-core governors in one pkexec. `perCore` is a parallel
// list keyed by online-cpuN order matching Snapshot::cores.
NEXISCORESHARED_EXPORT bool writePerCoreGovernors(const QList<QPair<int, QString>> &perCore);

// SSO-29427: everything one Apply (or the launch restore) wants written.
// Composed into a single `sh -c` and a single elevated call, so the user is
// asked for the admin password once per action, not once per setting.
struct NEXISCORESHARED_EXPORT ApplyRequest {
    QString wholeGovernor;                          // empty: leave alone
    QList<QPair<int, QString>> perCoreGovernors;    // empty: leave alone
    bool setFreqRange = false;
    quint64 minKHz = 0;
    quint64 maxKHz = 0;
    bool setTurbo = false;
    bool turboOn = false;
};

// Validates `req` and composes the root script ("" when there is nothing to
// write). Returns false — and elevates nothing — on invalid input (governor
// outside [a-zA-Z_], min == 0 / max == 0 / min > max, no turbo knob, ...).
NEXISCORESHARED_EXPORT bool buildApplyScript(const ApplyRequest &req, QString *script);

// buildApplyScript() + at most one sudoExecWithStatus. True when the script
// ran clean or there was nothing to do.
NEXISCORESHARED_EXPORT bool applyAll(const ApplyRequest &req);

} // namespace CpuTuning

#endif // CPU_TUNING_H
