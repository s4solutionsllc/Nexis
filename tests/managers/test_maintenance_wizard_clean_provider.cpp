// SSO-29426: System Checkup ("Clean Safe Items") must prompt for the admin
// password once per run, not once per root-owned item.
//
// These tests drive the REAL MaintenanceWizardCleanProvider /
// SystemCleanerProvider / CleanerService (not a replica) and count calls to
// the CleanerService::runElevatedBatch() seam — one call == one pkexec /
// osascript prompt in production.

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include "Pages/Dashboard/maintenance_wizard_clean_provider.h"
#include "Pages/SystemCleaner/system_cleaner_provider.h"
#include "Common/trust_safety_runner.h"
#include "Managers/cleaner_service.h"

namespace {

class CountingCleanerService : public CleanerService
{
public:
    struct Call { QStringList paths; QList<StaleSnapRevision> snaps; };
    QList<Call> calls;
    QStringList removeElevatedPaths;   // legacy seam: reached only for rm-only batches

    bool currentUserOwns(const QString &) const override { return pretendUserOwns; }
    bool pretendUserOwns = false;

protected:
    void runElevatedBatch(const QStringList &rmPaths,
                          const QList<StaleSnapRevision> &snaps) override
    {
        calls.append({rmPaths, snaps});
        for (const QString &p : rmPaths)
            QFile::remove(p);
        for (const StaleSnapRevision &rev : snaps)
            QFile::remove(rev.filePath);   // `snap remove` deletes the .snap
    }
};

QFileInfoList makeFiles(const QString &dir, const QString &prefix, int count)
{
    QDir().mkpath(dir);
    QFileInfoList out;
    for (int i = 0; i < count; ++i) {
        const QString path = QStringLiteral("%1/%2%3.bin").arg(dir, prefix).arg(i);
        QFile f(path);
        if (f.open(QIODevice::WriteOnly)) {
            f.write(QByteArray(64, 'x'));
            f.close();
        }
        out << QFileInfo(path);
    }
    return out;
}

} // namespace

class TestMaintenanceWizardCleanProvider : public QObject
{
    Q_OBJECT

private slots:
    // Ported from the retired replica-based test_maintenance_wizard_trust_safety.cpp
    // (SSO-15481), now against the real provider.
    void scan_emitsOneItemPerFileInSafeCategories();
    void scan_skipsCategoriesNotInSafeList();
    void scan_stopsWhenCancelled();
    void allItemsAreStandardRisk();
    void perItemSelection_onlyRemovesCheckedItems();

    void rootOwnedFilesInTwoCategories_oneElevatedCall();
    void filesAndSnapRevisions_oneElevatedCall_snapNeverReachesRm();
    void dryRun_zeroElevatedCalls_nothingRemoved();
    void unmatchedSnapCategoryEntry_neverReachesRm();
    void userOwnedPaths_neverElevated();
    void systemCleanerProvider_filesAndSnaps_oneElevatedCall();
    void buildElevatedBatchArgs_pathsArePositionalNotInScript();
    void buildElevatedBatchArgs_snapValuesQuoted_optionLookingNameDropped();
    void buildElevatedBatchArgs_manyPaths_eachArgUnderPerArgLimit();
};

void TestMaintenanceWizardCleanProvider::scan_emitsOneItemPerFileInSafeCategories()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CleanerService::ScanResult scan;
    scan.categoryFiles[CleanerService::PACKAGE_CACHE]    = makeFiles(tmp.path() + "/pkg", "p", 2);
    scan.categoryFiles[CleanerService::APPLICATION_LOGS] = makeFiles(tmp.path() + "/log", "l", 2);

    MaintenanceWizardCleanProvider provider(
        scan, {CleanerService::PACKAGE_CACHE, CleanerService::APPLICATION_LOGS}, nullptr);
    QStringList seen;
    const auto items = TrustSafetyRunner::scanSynchronous(
        &provider, nullptr, [&](const TrustSafetyActionItem &i) { seen << i.id; });
    QCOMPARE(items.size(), 4);
    QCOMPARE(seen.size(), 4);
}

void TestMaintenanceWizardCleanProvider::scan_skipsCategoriesNotInSafeList()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CleanerService::ScanResult scan;
    scan.categoryFiles[CleanerService::PACKAGE_CACHE]    = makeFiles(tmp.path() + "/pkg", "p", 2);
    scan.categoryFiles[CleanerService::APPLICATION_LOGS] = makeFiles(tmp.path() + "/log", "l", 2);

    MaintenanceWizardCleanProvider provider(scan, {CleanerService::PACKAGE_CACHE}, nullptr);
    QCOMPARE(TrustSafetyRunner::scanSynchronous(&provider, nullptr).size(), 2);
}

void TestMaintenanceWizardCleanProvider::scan_stopsWhenCancelled()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CleanerService::ScanResult scan;
    scan.categoryFiles[CleanerService::PACKAGE_CACHE]    = makeFiles(tmp.path() + "/pkg", "p", 2);
    scan.categoryFiles[CleanerService::APPLICATION_LOGS] = makeFiles(tmp.path() + "/log", "l", 2);

    MaintenanceWizardCleanProvider provider(
        scan, {CleanerService::PACKAGE_CACHE, CleanerService::APPLICATION_LOGS}, nullptr);
    QAtomicInt cancelled{0};
    int count = 0;
    const auto items = TrustSafetyRunner::scanSynchronous(
        &provider, &cancelled, [&](const TrustSafetyActionItem &) {
            if (++count == 1)
                cancelled.storeRelaxed(1);
        });
    QCOMPARE(items.size(), 1);
}

void TestMaintenanceWizardCleanProvider::allItemsAreStandardRisk()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CleanerService::ScanResult scan;
    scan.categoryFiles[CleanerService::PACKAGE_CACHE] = makeFiles(tmp.path() + "/pkg", "p", 2);

    MaintenanceWizardCleanProvider provider(scan, {CleanerService::PACKAGE_CACHE}, nullptr);
    for (const auto &item : TrustSafetyRunner::scanSynchronous(&provider, nullptr))
        QCOMPARE(item.riskTier, TrustSafetyActionItem::RiskTier::Standard);
}

void TestMaintenanceWizardCleanProvider::perItemSelection_onlyRemovesCheckedItems()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CleanerService::ScanResult scan;
    scan.categoryFiles[CleanerService::PACKAGE_CACHE] = makeFiles(tmp.path() + "/pkg", "p", 2);

    CountingCleanerService cs;
    MaintenanceWizardCleanProvider provider(scan, {CleanerService::PACKAGE_CACHE}, &cs);
    const auto all = TrustSafetyRunner::scanSynchronous(&provider, nullptr);
    QCOMPARE(all.size(), 2);

    const auto summary = TrustSafetyRunner::executeSynchronous(
        &provider, {all.first()}, /*dryRun=*/false, nullptr);
    QCOMPARE(summary.totalItemsRequested, 1);
    QCOMPARE(summary.totalItemsSucceeded, 1);
    QVERIFY(!QFile::exists(all[0].command));
    QVERIFY(QFile::exists(all[1].command));     // deselected item survives
    QCOMPARE(cs.calls.size(), 1);
}

void TestMaintenanceWizardCleanProvider::rootOwnedFilesInTwoCategories_oneElevatedCall()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    CleanerService::ScanResult scan;
    scan.categoryFiles[CleanerService::PACKAGE_CACHE]    = makeFiles(tmp.path() + "/pkg", "p", 3);
    scan.categoryFiles[CleanerService::APPLICATION_LOGS] = makeFiles(tmp.path() + "/log", "l", 2);

    CountingCleanerService cs;
    MaintenanceWizardCleanProvider provider(
        scan, {CleanerService::PACKAGE_CACHE, CleanerService::APPLICATION_LOGS}, &cs);

    const QList<TrustSafetyActionItem> items = TrustSafetyRunner::scanSynchronous(&provider, nullptr);
    QCOMPARE(items.size(), 5);

    const TrustSafetyRunSummary summary =
        TrustSafetyRunner::executeSynchronous(&provider, items, /*dryRun=*/false, nullptr);

    QCOMPARE(summary.totalItemsSucceeded, 5);
    QCOMPARE(cs.calls.size(), 1);               // ONE prompt for the whole run
    QCOMPARE(cs.calls.first().paths.size(), 5);
    QVERIFY(cs.calls.first().snaps.isEmpty());
    for (const TrustSafetyActionItem &item : items)
        QVERIFY(!QFile::exists(item.command));
}

void TestMaintenanceWizardCleanProvider::filesAndSnapRevisions_oneElevatedCall_snapNeverReachesRm()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QDir().mkpath(tmp.path() + "/snaps");

    QList<StaleSnapRevision> revs;
    QFileInfoList snapFiles;
    for (int i = 0; i < 2; ++i) {
        StaleSnapRevision rev;
        rev.name = QStringLiteral("app%1").arg(i);
        rev.revision = QString::number(100 + i);
        rev.filePath = QStringLiteral("%1/snaps/%2_%3.snap").arg(tmp.path(), rev.name, rev.revision);
        rev.size = 64;
        QFile f(rev.filePath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArray(64, 's'));
        f.close();
        revs << rev;
        snapFiles << QFileInfo(rev.filePath);
    }

    CleanerService::ScanResult scan;
    scan.categoryFiles[CleanerService::PACKAGE_CACHE] = makeFiles(tmp.path() + "/pkg", "p", 3);
    scan.categoryFiles[CleanerService::SNAP_FLATPAK_REVISIONS] = snapFiles;

    CountingCleanerService cs;
    MaintenanceWizardCleanProvider provider(
        scan, {CleanerService::PACKAGE_CACHE, CleanerService::SNAP_FLATPAK_REVISIONS}, &cs,
        nullptr, revs);

    const QList<TrustSafetyActionItem> items = TrustSafetyRunner::scanSynchronous(&provider, nullptr);
    QCOMPARE(items.size(), 5);

    const TrustSafetyRunSummary summary =
        TrustSafetyRunner::executeSynchronous(&provider, items, /*dryRun=*/false, nullptr);

    QCOMPARE(summary.totalItemsSucceeded, 5);
    QCOMPARE(cs.calls.size(), 1);                       // files + snaps share one prompt
    QCOMPARE(cs.calls.first().paths.size(), 3);
    QCOMPARE(cs.calls.first().snaps.size(), 2);
    for (const StaleSnapRevision &rev : revs)
        QVERIFY(!cs.calls.first().paths.contains(rev.filePath));   // never `rm`'d
}

void TestMaintenanceWizardCleanProvider::dryRun_zeroElevatedCalls_nothingRemoved()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    CleanerService::ScanResult scan;
    scan.categoryFiles[CleanerService::PACKAGE_CACHE]    = makeFiles(tmp.path() + "/pkg", "p", 2);
    scan.categoryFiles[CleanerService::APPLICATION_LOGS] = makeFiles(tmp.path() + "/log", "l", 2);

    CountingCleanerService cs;
    MaintenanceWizardCleanProvider provider(
        scan, {CleanerService::PACKAGE_CACHE, CleanerService::APPLICATION_LOGS}, &cs);

    const QList<TrustSafetyActionItem> items = TrustSafetyRunner::scanSynchronous(&provider, nullptr);
    const TrustSafetyRunSummary summary =
        TrustSafetyRunner::executeSynchronous(&provider, items, /*dryRun=*/true, nullptr);

    QVERIFY(summary.dryRun);
    QCOMPARE(summary.totalItemsSucceeded, 4);
    QCOMPARE(cs.calls.size(), 0);
    for (const TrustSafetyActionItem &item : items)
        QVERIFY(QFile::exists(item.command));
}

void TestMaintenanceWizardCleanProvider::unmatchedSnapCategoryEntry_neverReachesRm()
{
    // SNAP_FLATPAK_REVISIONS also carries unused-Flatpak runtime directories.
    // They are not snap revisions and must not be sent to `rm`.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QDir().mkpath(tmp.path() + "/runtime/org.example.Platform");

    CleanerService::ScanResult scan;
    scan.categoryFiles[CleanerService::SNAP_FLATPAK_REVISIONS] =
        { QFileInfo(tmp.path() + "/runtime/org.example.Platform") };

    CountingCleanerService cs;
    MaintenanceWizardCleanProvider provider(
        scan, {CleanerService::SNAP_FLATPAK_REVISIONS}, &cs);

    const QList<TrustSafetyActionItem> items = TrustSafetyRunner::scanSynchronous(&provider, nullptr);
    QCOMPARE(items.size(), 1);
    TrustSafetyRunner::executeSynchronous(&provider, items, /*dryRun=*/false, nullptr);

    QCOMPARE(cs.calls.size(), 0);
    QVERIFY(QDir(tmp.path() + "/runtime/org.example.Platform").exists());
}

void TestMaintenanceWizardCleanProvider::userOwnedPaths_neverElevated()
{
    // Only paths cleanFiles() classifies as root-owned may be elevated; a
    // user-owned path is removed unprivileged and stays out of the script.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    CleanerService::ScanResult scan;
    scan.categoryFiles[CleanerService::APPLICATION_CACHES] = makeFiles(tmp.path() + "/c", "c", 3);

    CountingCleanerService cs;
    cs.pretendUserOwns = true;
    MaintenanceWizardCleanProvider provider(scan, {CleanerService::APPLICATION_CACHES}, &cs);

    const QList<TrustSafetyActionItem> items = TrustSafetyRunner::scanSynchronous(&provider, nullptr);
    const TrustSafetyRunSummary summary =
        TrustSafetyRunner::executeSynchronous(&provider, items, /*dryRun=*/false, nullptr);

    QCOMPARE(summary.totalItemsSucceeded, 3);
    QVERIFY(cs.calls.isEmpty() || cs.calls.first().paths.isEmpty());
    for (const TrustSafetyActionItem &item : items)
        QVERIFY(!QFile::exists(item.command));
}

void TestMaintenanceWizardCleanProvider::systemCleanerProvider_filesAndSnaps_oneElevatedCall()
{
    // The System Cleaner page used two elevated calls (one rm, one snap
    // script) for a mixed selection; it now shares the single batch.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QDir().mkpath(tmp.path() + "/snaps");

    StaleSnapRevision rev;
    rev.name = "app"; rev.revision = "7";
    rev.filePath = tmp.path() + "/snaps/app_7.snap";
    rev.size = 8;
    QFile f(rev.filePath);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("snapdata");
    f.close();

    SystemCleanerProvider::Config cfg;
    cfg.packageCaches = makeFiles(tmp.path() + "/pkg", "p", 3);
    cfg.snapRevisions = { rev };

    CountingCleanerService cs;
    SystemCleanerProvider provider(cfg, &cs, nullptr);

    const QList<TrustSafetyActionItem> items = TrustSafetyRunner::scanSynchronous(&provider, nullptr);
    QCOMPARE(items.size(), 4);
    const TrustSafetyRunSummary summary =
        TrustSafetyRunner::executeSynchronous(&provider, items, /*dryRun=*/false, nullptr);

    QCOMPARE(summary.totalItemsSucceeded, 4);
    QCOMPARE(cs.calls.size(), 1);
    QCOMPARE(cs.calls.first().paths.size(), 3);
    QCOMPARE(cs.calls.first().snaps.size(), 1);
}

void TestMaintenanceWizardCleanProvider::buildElevatedBatchArgs_pathsArePositionalNotInScript()
{
    const QString hostile = QStringLiteral("/var/cache/x'; touch /tmp/pwned; '");
    const QString dashed  = QStringLiteral("-rf");
    StaleSnapRevision rev;
    rev.name = "firefox"; rev.revision = "4173";

    const QStringList args = CleanerService::buildElevatedBatchArgs({hostile, dashed}, {rev});

    QCOMPARE(args.value(0), QStringLiteral("-c"));
    const QString script = args.value(1);
    QCOMPARE(args.value(2), QStringLiteral("sh"));          // $0
    QCOMPARE(args.mid(3), (QStringList{hostile, dashed}));  // $1.. verbatim
    QVERIFY(script.contains(QStringLiteral("rm -rf -- \"$@\"")));   // `--` guard kept
    QVERIFY(!script.contains(QStringLiteral("pwned")));              // data never in script text
    QVERIFY(script.contains(QStringLiteral("snap remove 'firefox' --revision='4173'")));
}

void TestMaintenanceWizardCleanProvider::buildElevatedBatchArgs_snapValuesQuoted_optionLookingNameDropped()
{
    StaleSnapRevision evil;
    evil.name = QStringLiteral("a'; reboot; '");
    evil.revision = QStringLiteral("1'; reboot; '");
    StaleSnapRevision opt;
    opt.name = QStringLiteral("--help"); opt.revision = "1";
    StaleSnapRevision blank;

    const QStringList args = CleanerService::buildElevatedBatchArgs({}, {evil, opt, blank});
    const QString script = args.value(1);

    QCOMPARE(args.size(), 3);                               // no positional paths
    QVERIFY(!script.contains(QStringLiteral("rm -rf")));
    QVERIFY(script.contains(QStringLiteral("'a'\\''; reboot; '\\'''")));   // fully quoted
    QVERIFY(!script.contains(QStringLiteral("--help")));
    QCOMPARE(script.count(QStringLiteral("snap remove")), 1);
}

void TestMaintenanceWizardCleanProvider::buildElevatedBatchArgs_manyPaths_eachArgUnderPerArgLimit()
{
    // Linux caps a single argv string at 128 KiB (MAX_ARG_STRLEN); positional
    // paths keep every string short however large the selection is, whereas
    // an inlined script would exceed it for a big package cache.
    QStringList paths;
    for (int i = 0; i < 5000; ++i)
        paths << QStringLiteral("/var/cache/apt/archives/some-long-package-name-%1_1.2.3-4_amd64.deb").arg(i);

    const QStringList args = CleanerService::buildElevatedBatchArgs(paths, {});
    for (const QString &a : args)
        QVERIFY(a.toUtf8().size() < 128 * 1024);
    QCOMPARE(args.size(), 3 + paths.size());
}

QTEST_MAIN(TestMaintenanceWizardCleanProvider)
#include "test_maintenance_wizard_clean_provider.moc"
