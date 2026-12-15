#include "command_util.h"

#include <QDebug>
#include <QTemporaryFile>

ExecResult CommandUtil::sudoExecWithStatus(const QString &cmd, QStringList args, QByteArray data, int timeoutMs)
{
    // SSO-29427: test interceptor (counts prompts, never elevates).
    ExecResult intercepted;
    if (CommandUtil::interceptSudo(cmd, args, data, intercepted))
        return intercepted;

    // SSO-3367 testing seam: route the call straight through execWithStatus so
    // unit tests can exercise sudoExec error reporting without osascript
    // asking the user for admin credentials. Production code must never set
    // this env var.
    if (qEnvironmentVariableIsSet("NEXIS_SUDO_BYPASS")) {
        return CommandUtil::execWithStatus(cmd, args, data);
    }

    // WI-33: shell-escape via the public helper so the construction layer is
    // covered by fixture tests; the osascript invocation itself is what we
    // can't unit-test.
    // SSO-29430: `osascript ... do shell script` does not forward stdin to the
    // shell command, so callers that pass `data` (e.g. `tee /etc/hosts`) would
    // read EOF and truncate their target. Hand the data over via a private
    // (0600, owner-only) temp file and redirect the elevated command's stdin
    // from it. Root can read it; it is removed when this function returns.
    QTemporaryFile stdinFile;
    QString stdinPath;
    if (!data.isEmpty()) {
        if (!stdinFile.open()) {
            ExecResult failed;
            failed.exitCode = -1;
            failed.error = QStringLiteral("Could not create temporary file for elevated input");
            return failed;
        }
        const qint64 written = stdinFile.write(data);
        stdinFile.close();
        if (written != data.size()) {
            ExecResult failed;
            failed.exitCode = -1;
            failed.error = QStringLiteral("Could not write temporary file for elevated input");
            return failed;
        }
        stdinPath = stdinFile.fileName();
    }

    const QString fullCmd = CommandUtil::buildMacOsSudoShellCommand(cmd, args, stdinPath);

    return CommandUtil::execWithStatus(
        QStringLiteral("osascript"),
        {QStringLiteral("-e"), QStringLiteral("do shell script \"%1\" with administrator privileges").arg(fullCmd)},
        QByteArray(),
        timeoutMs);
}

QString CommandUtil::sudoExec(const QString &cmd, QStringList args, QByteArray data, int timeoutMs)
{
    // SSO-3367: legacy thin wrapper. sudoExec used to swallow all errors and
    // return "" — the unified ExecResult path now logs failures while keeping
    // the same outward QString shape for unmigrated callers.
    const ExecResult result = CommandUtil::sudoExecWithStatus(cmd, args, data, timeoutMs);

    if (!result.ok()) {
        qCritical().nospace() << "CommandUtil::sudoExec failed: " << cmd
                              << " " << args
                              << " (exitCode=" << result.exitCode
                              << ", error=" << result.error << ")";
    }

    return result.output;
}
