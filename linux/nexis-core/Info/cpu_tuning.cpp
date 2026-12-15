#include "cpu_tuning.h"

#include "Utils/command_util.h"
#include "Utils/file_util.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>

namespace CpuTuning {

namespace {

constexpr const char *kCpuRoot        = "/sys/devices/system/cpu";
constexpr const char *kCpufreqBoost   = "/sys/devices/system/cpu/cpufreq/boost";
constexpr const char *kPstateNoTurbo  = "/sys/devices/system/cpu/intel_pstate/no_turbo";

QString cpuPath(int index, const QString &sub)
{
    return QStringLiteral("%1/cpu%2/cpufreq/%3")
        .arg(QString::fromLatin1(kCpuRoot)).arg(index).arg(sub);
}

QList<int> onlineCpuIndices()
{
    QList<int> indices;
    QDir root(kCpuRoot);
    static const QRegularExpression re(R"(^cpu(\d+)$)");
    for (const QString &name :
         root.entryList(QStringList() << "cpu[0-9]*",
                        QDir::Dirs | QDir::NoDotAndDotDot)) {
        const auto m = re.match(name);
        if (!m.hasMatch())
            continue;
        // Only include entries that actually have a cpufreq subdirectory —
        // offline or disabled cores lack it.
        if (!QFileInfo::exists(cpuPath(m.captured(1).toInt(), QString())))
            continue;
        indices.append(m.captured(1).toInt());
    }
    std::sort(indices.begin(), indices.end());
    return indices;
}

quint64 readUlongLong(const QString &path)
{
    const QString s = FileUtil::readStringFromFile(path).trimmed();
    bool ok = false;
    const quint64 v = s.toULongLong(&ok);
    return ok ? v : 0;
}

Turbo readTurbo(const QString &driver)
{
    // Intel pstate: /sys/.../intel_pstate/no_turbo — 0 = turbo on, 1 = off.
    if (QFileInfo::exists(kPstateNoTurbo)) {
        const QString s = FileUtil::readStringFromFile(kPstateNoTurbo).trimmed();
        return (s == "0") ? Turbo::On : Turbo::Off;
    }
    // acpi-cpufreq / amd-pstate (when not in active mode):
    if (QFileInfo::exists(kCpufreqBoost)) {
        const QString s = FileUtil::readStringFromFile(kCpufreqBoost).trimmed();
        return (s == "1") ? Turbo::On : Turbo::Off;
    }
    Q_UNUSED(driver)
    return Turbo::Unsupported;
}

} // namespace

Snapshot readSnapshot()
{
    Snapshot s;
    const auto indices = onlineCpuIndices();
    if (indices.isEmpty())
        return s;
    s.available = true;

    s.scalingDriver = FileUtil::readStringFromFile(
        cpuPath(indices.first(), "scaling_driver")).trimmed();

    const QString governors = FileUtil::readStringFromFile(
        cpuPath(indices.first(), "scaling_available_governors")).trimmed();
    if (!governors.isEmpty())
        s.availableGovernors = governors.split(' ', Qt::SkipEmptyParts);

    s.turbo = readTurbo(s.scalingDriver);

    for (int idx : indices) {
        CoreSnapshot c;
        c.index        = idx;
        c.governor     = FileUtil::readStringFromFile(
                            cpuPath(idx, "scaling_governor")).trimmed();
        c.scalingMinKHz = readUlongLong(cpuPath(idx, "scaling_min_freq"));
        c.scalingMaxKHz = readUlongLong(cpuPath(idx, "scaling_max_freq"));
        c.cpuinfoMinKHz = readUlongLong(cpuPath(idx, "cpuinfo_min_freq"));
        c.cpuinfoMaxKHz = readUlongLong(cpuPath(idx, "cpuinfo_max_freq"));
        s.cores.append(c);
    }

    return s;
}

namespace {

// Each builder returns one shell stanza, or a null QString when the input is
// invalid (so the caller refuses the whole script rather than eliding it).
// All values are validated here because the result runs as root via `sh -c`.

QString freqRangeStanza(quint64 minKHz, quint64 maxKHz)
{
    if (minKHz == 0 || maxKHz == 0 || minKHz > maxKHz)
        return QString();

    // Kernel enforces min <= max atomically per-file. If we lower max below
    // current min we have to write min first, else we'd get EINVAL. Write
    // min first unconditionally — harmless otherwise.
    return QStringLiteral(
        "echo %1 | tee /sys/devices/system/cpu/cpu*/cpufreq/scaling_min_freq >/dev/null "
        "&& echo %2 | tee /sys/devices/system/cpu/cpu*/cpufreq/scaling_max_freq >/dev/null")
        .arg(minKHz).arg(maxKHz);
}

QString turboStanza(bool on)
{
    if (QFileInfo::exists(kPstateNoTurbo))
        return QStringLiteral("echo %1 > %2").arg(on ? 0 : 1).arg(kPstateNoTurbo);
    if (QFileInfo::exists(kCpufreqBoost))
        return QStringLiteral("echo %1 > %2").arg(on ? 1 : 0).arg(kCpufreqBoost);
    return QString();
}

bool validGovernor(const QString &governor)
{
    return !governor.isEmpty() && !governor.contains(QRegularExpression("[^a-zA-Z_]"));
}

QString wholeGovernorStanza(const QString &governor)
{
    if (!validGovernor(governor))
        return QString();   // defensive — these go through sh -c
    return QStringLiteral(
        "echo %1 | tee /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor >/dev/null")
        .arg(governor);
}

QString perCoreGovernorStanza(const QList<QPair<int, QString>> &perCore)
{
    if (perCore.isEmpty())
        return QString();

    // Validate all inputs before composing the shell command — refuse
    // anything that could be mistaken for an injection.
    QStringList stanzas;
    stanzas.reserve(perCore.size());
    for (const auto &pair : perCore) {
        if (pair.first < 0 || !validGovernor(pair.second))
            return QString();
        stanzas << QStringLiteral("echo %1 > %2")
            .arg(pair.second).arg(cpuPath(pair.first, "scaling_governor"));
    }
    return stanzas.join(" && ");
}

// FR-117 (SSO-3367/SSO-3471): sudoExecWithStatus's exit code is authoritative
// for the pkexec write, replacing the sysfs read-back.
bool runScript(const QString &script, const char *what)
{
    const ExecResult result = CommandUtil::sudoExecWithStatus("sh", {"-c", script});
    if (!result.ok())
        qWarning() << "cpu_tuning: failed to write" << what << ":" << result.error;
    return result.ok();
}

} // namespace

bool buildApplyScript(const ApplyRequest &req, QString *script)
{
    // Order matters: whole-CPU governor first so per-core overrides on top
    // make sense; frequency min is written before max (see freqRangeStanza);
    // turbo last. Joined with && so the first failing write stops the rest
    // and the exit status reports it — same as the old sequential calls.
    QStringList stanzas;
    if (!req.wholeGovernor.isEmpty()) {
        const QString s = wholeGovernorStanza(req.wholeGovernor);
        if (s.isNull()) return false;
        stanzas << s;
    }
    if (!req.perCoreGovernors.isEmpty()) {
        const QString s = perCoreGovernorStanza(req.perCoreGovernors);
        if (s.isNull()) return false;
        stanzas << s;
    }
    if (req.setFreqRange) {
        const QString s = freqRangeStanza(req.minKHz, req.maxKHz);
        if (s.isNull()) return false;
        stanzas << s;
    }
    if (req.setTurbo) {
        const QString s = turboStanza(req.turboOn);
        if (s.isNull()) return false;
        stanzas << s;
    }
    if (script)
        *script = stanzas.join(" && ");
    return true;
}

bool applyAll(const ApplyRequest &req)
{
    QString script;
    if (!buildApplyScript(req, &script))
        return false;
    if (script.isEmpty())
        return true;   // nothing to write — never elevate for nothing
    // SSO-29427: ONE sh -c, ONE elevation, whatever the number of settings.
    return runScript(script, "cpu tuning settings");
}

bool writeFreqRange(quint64 minKHz, quint64 maxKHz)
{
    ApplyRequest r;
    r.setFreqRange = true; r.minKHz = minKHz; r.maxKHz = maxKHz;
    return applyAll(r);
}

bool writeTurbo(bool on)
{
    ApplyRequest r;
    r.setTurbo = true; r.turboOn = on;
    return applyAll(r);
}

bool writeGovernor(int cpuIndex, const QString &governor)
{
    if (cpuIndex < 0) {
        ApplyRequest r;
        r.wholeGovernor = governor;
        return !governor.isEmpty() && applyAll(r);
    }
    ApplyRequest r;
    r.perCoreGovernors = {qMakePair(cpuIndex, governor)};
    return applyAll(r);
}

bool writePerCoreGovernors(const QList<QPair<int, QString>> &perCore)
{
    if (perCore.isEmpty())
        return false;
    ApplyRequest r;
    r.perCoreGovernors = perCore;
    return applyAll(r);
}

} // namespace CpuTuning
