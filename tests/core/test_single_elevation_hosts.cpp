// SSO-29427: Tools -> Hosts -> Save must ask for the admin password once.
// Backup + write are one elevated call; the test counts calls through
// CommandUtil::setSudoInterceptor against the real HostService, and runs the
// real script (with /etc paths redirected into a temp dir) to prove the
// "backup failed => nothing written" exit contract.

#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

#include "Services/host_service.h"
#include "Utils/command_util.h"

namespace {

// Run the production script with /etc/hosts redirected into `dir`.
int runScript(const QStringList &args, const QString &dir, const QByteArray &in, QString *err)
{
    QString script = args.value(1);
    script.replace("/etc/hosts", dir + "/hosts");
    QProcess p;
    p.start("sh", {"-c", script});
    p.write(in);
    p.closeWriteChannel();
    p.waitForFinished(10000);
    *err = QString::fromUtf8(p.readAllStandardError());
    return p.exitCode();
}

QByteArray slurp(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QStringList captureScript(const QStringList &content)
{
    QStringList captured;
    CommandUtil::setSudoInterceptor([&](const QString &, const QStringList &args,
                                        const QByteArray &, ExecResult &out) {
        captured = args;
        out.exitCode = 0;
        return true;
    });
    HostService::ins()->saveHostFileWithBackup(content);
    CommandUtil::setSudoInterceptor({});
    return captured;
}

} // namespace

class TestSingleElevationHosts : public QObject
{
    Q_OBJECT

private slots:
    void cleanup() { CommandUtil::setSudoInterceptor({}); }

    void save_isOneElevatedCall_contentOnStdin();
    void realScript_backsUpThenWrites();
    void realScript_backupFailure_exits73_andWritesNothing();
    void outcome_backupFailureIsDistinctFromCancel();
};

void TestSingleElevationHosts::save_isOneElevatedCall_contentOnStdin()
{
    int calls = 0;
    QByteArray stdinSeen;
    QStringList argsSeen;
    CommandUtil::setSudoInterceptor([&](const QString &cmd, const QStringList &args,
                                        const QByteArray &data, ExecResult &out) {
        ++calls;
        if (cmd != QStringLiteral("sh"))
            qWarning("unexpected elevated command: %s", qPrintable(cmd));
        argsSeen = args;
        stdinSeen = data;
        out.exitCode = 0;
        return true;
    });

    const QStringList content = {"127.0.0.1 localhost", "# $(id) `reboot` ; rm -rf /"};
    QCOMPARE(HostService::ins()->saveHostFileWithBackup(content),
             HostService::SaveOutcome::Saved);

    QCOMPARE(calls, 1);
    QCOMPARE(stdinSeen, QByteArray("127.0.0.1 localhost\n# $(id) `reboot` ; rm -rf /\n"));
    // Content is data on stdin, never part of the command line.
    QVERIFY(!argsSeen.join(' ').contains("localhost"));
    QVERIFY(argsSeen.value(1).contains("cp -p /etc/hosts /etc/hosts.nexis-backup"));
    QVERIFY(argsSeen.value(1).contains("tee /etc/hosts"));
}

void TestSingleElevationHosts::realScript_backsUpThenWrites()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QFile f(dir.filePath("hosts"));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("old\n");
    f.close();

    const QStringList script = captureScript({"new"});
    QString err;
    QCOMPARE(runScript(script, dir.path(), "new\n", &err), 0);
    QCOMPARE(slurp(dir.filePath("hosts")), QByteArray("new\n"));
    QCOMPARE(slurp(dir.filePath("hosts.nexis-backup")), QByteArray("old\n"));
}

void TestSingleElevationHosts::realScript_backupFailure_exits73_andWritesNothing()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    // No source hosts file in the temp dir, so `cp -p` fails.
    const QStringList script = captureScript({"new"});
    QString err;
    QCOMPARE(runScript(script, dir.path(), "new\n", &err), HostService::kBackupFailedExitCode);
    QVERIFY(err.contains(HostService::backupFailedMarker()));
    QVERIFY2(!QFile::exists(dir.filePath("hosts")), "backup failure must write nothing");
}

void TestSingleElevationHosts::outcome_backupFailureIsDistinctFromCancel()
{
    auto outcomeFor = [](int exitCode, const QString &err) {
        CommandUtil::setSudoInterceptor([=](const QString &, const QStringList &,
                                            const QByteArray &, ExecResult &out) {
            out.exitCode = exitCode;
            out.error = err;
            return true;
        });
        return HostService::ins()->saveHostFileWithBackup({"x"});
    };
    using O = HostService::SaveOutcome;
    QCOMPARE(outcomeFor(HostService::kBackupFailedExitCode, ""), O::BackupFailed);
    // macOS: osascript reports exit 1 with the marker in its error text.
    QCOMPARE(outcomeFor(1, QStringLiteral("execution error: NEXIS_HOSTS_BACKUP_FAILED (73)")),
             O::BackupFailed);
    QCOMPARE(outcomeFor(126, "Error: Request dismissed"), O::Failed);   // pkexec cancel
    QCOMPARE(outcomeFor(1, "tee: /etc/hosts: Permission denied"), O::Failed);
}

QTEST_MAIN(TestSingleElevationHosts)
#include "test_single_elevation_hosts.moc"
