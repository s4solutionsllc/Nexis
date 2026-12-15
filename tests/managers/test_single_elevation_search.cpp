// SSO-29427: Search -> select several results -> Delete / Move to Trash must
// ask for the admin password once. FileSearchService batches every path the
// user does not own into one elevated call; owned paths stay unprivileged.
// The tests count elevated calls through CommandUtil::setSudoInterceptor on
// the real service and run the real script (unprivileged, on temp files) to
// prove hostile file names stay inert.

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <atomic>

#include "Services/file_search_service.h"
#include "Utils/command_util.h"

namespace {

// A user name nobody owns files as, so every temp file counts as "not owned".
const QString kOtherUser = QStringLiteral("nexis-test-not-the-owner");

QString touch(const QString &dir, const QString &name)
{
    const QString path = dir + "/" + name;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return QString();
    f.write("x");
    return path;
}

ExecResult runUnprivileged(const QString &cmd, const QStringList &args)
{
    QProcess p;
    p.start(cmd, args);
    p.waitForFinished(10000);
    ExecResult r;
    r.exitCode = p.exitCode();
    r.output = QString::fromUtf8(p.readAllStandardOutput());
    r.error = QString::fromUtf8(p.readAllStandardError());
    return r;
}

} // namespace

class TestSingleElevationSearch : public QObject
{
    Q_OBJECT

private slots:
    void cleanup() { CommandUtil::setSudoInterceptor({}); }

    void delete_manyNotOwnedFiles_isOneElevatedCall_hostileNamesInert();
    void delete_ownedFiles_neverElevate();
    void delete_mixedSelection_elevatesOnceForNotOwnedOnly();
    void delete_cancelledPrompt_reportsEveryPathAsError();
    void trash_manyNotOwnedFiles_isOneElevatedCall();
    void moveArgs_realScript_movesHostileNamesAndSurvivesFailure();
};

void TestSingleElevationSearch::delete_manyNotOwnedFiles_isOneElevatedCall_hostileNamesInert()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QStringList paths;
    for (const QString &n : {"a b", "it's", "-rf", "$(touch pwned)", "plain.txt"})
        paths << touch(tmp.path(), n);
    for (const QString &p : paths)
        QVERIFY2(!p.isEmpty() && QFile::exists(p), qPrintable(p));

    std::atomic<int> calls{0};
    CommandUtil::setSudoInterceptor([&](const QString &cmd, const QStringList &args,
                                        const QByteArray &, ExecResult &out) {
        ++calls;
        out = runUnprivileged(cmd, args);
        return true;
    });

    FileSearchService *svc = FileSearchService::ins();
    QSignalSpy spy(svc, &FileSearchService::fileOperationFinished);
    svc->deleteFiles(paths, kOtherUser);

    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), paths.size(), 15000);
    QCOMPARE(calls.load(), 1);
    for (const QList<QVariant> &a : spy) {
        QCOMPARE(a.at(0).value<FileSearchService::FileOperation>(),
                 FileSearchService::FileOperation::Delete);
        QVERIFY2(!a.at(2).toBool(), qPrintable(a.at(1).toString()));
    }
    for (const QString &p : paths)
        QVERIFY2(!QFile::exists(p), qPrintable(p));
    QVERIFY(!QFile::exists(tmp.path() + "/pwned"));
}

void TestSingleElevationSearch::delete_ownedFiles_neverElevate()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QStringList paths{touch(tmp.path(), "one"), touch(tmp.path(), "two")};

    std::atomic<int> calls{0};
    CommandUtil::setSudoInterceptor([&](const QString &, const QStringList &,
                                        const QByteArray &, ExecResult &out) {
        ++calls;
        out.exitCode = 0;
        return true;
    });

    FileSearchService *svc = FileSearchService::ins();
    QSignalSpy spy(svc, &FileSearchService::fileOperationFinished);
    svc->deleteFiles(paths, QFileInfo(paths.first()).owner());

    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 2, 15000);
    QCOMPARE(calls.load(), 0);
    for (const QString &p : paths)
        QVERIFY(!QFile::exists(p));
}

void TestSingleElevationSearch::delete_mixedSelection_elevatesOnceForNotOwnedOnly()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString owned = touch(tmp.path(), "mine");
    const QString foreign = touch(tmp.path(), "theirs");
    // Every temp file is really ours; ownership is decided by comparing the
    // file owner with the `currentUser` argument, so one call passes the real
    // owner (unprivileged) and one passes a stranger (elevated).
    std::atomic<int> calls{0};
    CommandUtil::setSudoInterceptor([&](const QString &cmd, const QStringList &args,
                                        const QByteArray &, ExecResult &out) {
        ++calls;
        out = runUnprivileged(cmd, args);
        return true;
    });

    FileSearchService *svc = FileSearchService::ins();
    QSignalSpy spy(svc, &FileSearchService::fileOperationFinished);
    svc->deleteFiles({owned}, QFileInfo(owned).owner());   // unprivileged
    svc->deleteFiles({foreign}, kOtherUser);               // elevated
    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 2, 15000);
    QCOMPARE(calls.load(), 1);
    QVERIFY(!QFile::exists(owned));
    QVERIFY(!QFile::exists(foreign));
}

void TestSingleElevationSearch::delete_cancelledPrompt_reportsEveryPathAsError()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QStringList paths{touch(tmp.path(), "one"), touch(tmp.path(), "two")};

    std::atomic<int> calls{0};
    CommandUtil::setSudoInterceptor([&](const QString &, const QStringList &,
                                        const QByteArray &, ExecResult &out) {
        ++calls;
        out.exitCode = 126;
        out.error = QStringLiteral("Authentication cancelled");
        return true;
    });

    FileSearchService *svc = FileSearchService::ins();
    QSignalSpy spy(svc, &FileSearchService::fileOperationFinished);
    svc->deleteFiles(paths, kOtherUser);

    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 2, 15000);
    QCOMPARE(calls.load(), 1);
    for (const QList<QVariant> &a : spy)
        QVERIFY(a.at(2).toBool());
    for (const QString &p : paths)
        QVERIFY(QFile::exists(p));
}

void TestSingleElevationSearch::trash_manyNotOwnedFiles_isOneElevatedCall()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QStringList paths{touch(tmp.path(), "a"), touch(tmp.path(), "b"), touch(tmp.path(), "c")};

    // Stub the call (never touch the real Trash); a failing exit leaves the
    // sources in place, so every path must be reported as an error.
    std::atomic<int> calls{0};
    QStringList seen;
    QString seenCmd;
    CommandUtil::setSudoInterceptor([&](const QString &cmd, const QStringList &args,
                                        const QByteArray &, ExecResult &out) {
        ++calls;
        seen = args;
        seenCmd = cmd;
        out.exitCode = 1;
        return true;
    });

    FileSearchService *svc = FileSearchService::ins();
    QSignalSpy spy(svc, &FileSearchService::fileOperationFinished);
    svc->moveToTrashBatch(paths, kOtherUser);

    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 3, 15000);
    QCOMPARE(calls.load(), 1);
    QCOMPARE(seenCmd, QStringLiteral("sh"));
    // header ("-c", script, "sh") + 3 src/dest pairs
    QCOMPARE(seen.size(), 3 + 2 * paths.size());
    for (int i = 0; i < paths.size(); ++i)
        QCOMPARE(seen.at(3 + 2 * i), paths.at(i));
    for (const QList<QVariant> &a : spy) {
        QCOMPARE(a.at(0).value<FileSearchService::FileOperation>(),
                 FileSearchService::FileOperation::MoveToTrash);
        QVERIFY(a.at(2).toBool());
    }
}

void TestSingleElevationSearch::moveArgs_realScript_movesHostileNamesAndSurvivesFailure()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QDir(tmp.path()).mkdir("dest");
    const QString dest = tmp.path() + "/dest";
    const QString good1 = touch(tmp.path(), "it's $(x)");
    const QString dashed = touch(tmp.path(), "-n");
    const QString missing = tmp.path() + "/does-not-exist";
    const QString good2 = touch(tmp.path(), "z z");

    const ExecResult r = runUnprivileged(
        "sh", FileSearchService::buildElevatedMoveArgs(
                  {good1, dest, dashed, dest, missing, dest, good2, dest}));
    QVERIFY(r.exitCode != 0); // the missing one failed...
    QVERIFY(QFile::exists(dest + "/it's $(x)"));   // ...but the rest still moved
    QVERIFY(QFile::exists(dest + "/-n"));
    QVERIFY(QFile::exists(dest + "/z z"));
    QVERIFY(!QFile::exists(good1));
    QVERIFY(!QFile::exists(good2));
}

QTEST_MAIN(TestSingleElevationSearch)
#include "test_single_elevation_search.moc"
