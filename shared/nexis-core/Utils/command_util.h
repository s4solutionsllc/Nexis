#ifndef COMMAND_UTIL_H
#define COMMAND_UTIL_H

#include <QFuture>
#include <functional>
#include <QStringList>

#include "nexis-core_global.h"

// Unified result type for all CommandUtil entry points. Callers that need to
// distinguish failure from "ran but produced no output" should branch on
// `ok()`/`exitCode`; callers that just want the trimmed stdout can read
// `output` directly.
struct NEXISCORESHARED_EXPORT ExecResult {
    QString output;
    QString error;
    int exitCode = -1;

    // True only if the child reached normal exit with code 0 and QProcess
    // reported no start/run error. Convenience used at the call site.
    bool ok() const { return exitCode == 0; }
};

class NEXISCORESHARED_EXPORT CommandUtil
{
public:
    // -----------------------------------------------------------------------
    // Authoritative non-throwing API (SSO-3367 / audit A1).
    //
    // All four entry points share one contract:
    //   * No path throws.
    //   * Failure is reported via ExecResult: exitCode != 0 and `error`
    //     populated (QProcess errorString and/or captured stderr).
    //   * On success, `output` is the trimmed stdout, `exitCode == 0`.
    //
    // Privileged variants accept the platform-specific bypass seam
    // NEXIS_SUDO_BYPASS=1, which routes the call through execWithStatus
    // without pkexec/osascript so unit tests can exercise the path.
    // WI-21 (SSO-3383): callers invoking a polkit/osascript prompt should
    // pass a much larger timeoutMs (5+ minutes) so a slow password entry
    // does not race the 30 s cap. Use -1 to wait indefinitely.
    // -----------------------------------------------------------------------
    static ExecResult execWithStatus(const QString &cmd, QStringList args = QStringList(), int timeoutMs = 30000);
    static ExecResult execWithStatus(const QString &cmd, QStringList args, QByteArray data, int timeoutMs = 30000);
    static ExecResult sudoExecWithStatus(const QString &cmd, QStringList args = QStringList(), QByteArray data = QByteArray(), int timeoutMs = 30000);
    static QFuture<ExecResult> execAsync(const QString &cmd, QStringList args = QStringList(), int timeoutMs = 30000);

    // -----------------------------------------------------------------------
    // Legacy QString-returning entry points.
    //
    // Kept stable for the ~130 existing call sites; they delegate to the
    // *WithStatus variants above. Behaviour change from the pre-SSO-3367
    // contract: exec() no longer throws on QProcess error — it logs the
    // failure via qCritical and returns an empty QString (same outward shape
    // sudoExec already had). Per-subsystem migration to the *WithStatus
    // API is tracked under the SSO-3367 follow-up issues.
    // -----------------------------------------------------------------------
    static QString sudoExec(const QString &cmd, QStringList args = QStringList(), QByteArray data = QByteArray(), int timeoutMs = 30000);
    static QString exec(const QString &cmd, QStringList args = QStringList(), QByteArray data = QByteArray(), int timeoutMs = 30000);

    static bool isExecutable(const QString &cmd);

    // SSO-30422: quitting waits for the worker threads, so a slow background
    // check runs under a CancellableScope that lets cancelChecks() kill its
    // commands. Read-only work only: a killed command may be half done. Take
    // the token when the work is queued, so a later cancel also stops work that
    // has not started yet.
    class NEXISCORESHARED_EXPORT CancellableScope
    {
    public:
        explicit CancellableScope(quint64 token);
        ~CancellableScope();
    };
    static quint64 cancelToken();
    static void cancelChecks();
    // True only on a thread whose CancellableScope has been cancelled.
    static bool isCancelled();

    // SSO-29427 test seam: observe (and optionally replace) every elevated
    // invocation. The interceptor runs at the top of sudoExecWithStatus on
    // both platforms; when it returns true its `out` is the result and
    // nothing is executed. Tests use it to count password prompts — one
    // sudoExecWithStatus call == one pkexec/osascript prompt — without
    // popping a dialog or touching /etc. Pass an empty function to clear.
    // Never set in production code.
    using SudoInterceptor = std::function<bool(const QString &cmd,
                                               const QStringList &args,
                                               const QByteArray &data,
                                               ExecResult &out)>;
    static void setSudoInterceptor(SudoInterceptor interceptor);
    // Used by the platform sudoExecWithStatus implementations.
    static bool interceptSudo(const QString &cmd, const QStringList &args,
                              const QByteArray &data, ExecResult &out);

    // WI-33: builds the shell command string that the macOS `sudoExec`
    // implementation wraps into `osascript -e 'do shell script "..." with
    // administrator privileges'`. Single-quotes every argument, escapes
    // embedded single quotes by the standard `'\''` close-reopen trick, and
    // then escapes backslashes and double-quotes so the result is safe to
    // embed in the AppleScript string literal. Exposed for fixture tests.
    //
    // SSO-29430: `osascript ... do shell script` does NOT forward its own
    // stdin to the shell command (the command reads EOF). When `stdinFile` is
    // non-empty the command is suffixed with ` < '<stdinFile>'` so the
    // elevated process reads that file instead.
    static QString buildMacOsSudoShellCommand(const QString &cmd,
                                              const QStringList &args,
                                              const QString &stdinFile = QString());

    // SSO-29426: POSIX single-quote `value` so it is one inert shell word
    // (embedded `'` becomes `'\''`). Use for any value that must be spliced
    // into an `sh -c` script; prefer passing data as positional arguments.
    static QString shellQuoteSingle(const QString &value);
};

#endif // COMMAND_UTIL_H
