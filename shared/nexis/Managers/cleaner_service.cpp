#include "cleaner_service.h"
#include "app_in_use_gate.h"
#include "cleaning_profiles_service.h"
#include "schedule_manager.h"
#include "setting_manager.h"
#include <Managers/info_manager.h>
#include <Managers/tool_manager.h>
#include <Services/snapshot_service.h>
#include <Tools/lifecycle_audit_log.h>
#include <Tools/lifecycle_deny_list.h>
#include <Utils/command_util.h>
#include <Utils/file_util.h>
#include <Utils/format_util.h>
#include <Utils/headless_util.h>
#include <QCoreApplication>
#include <QDir>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QTextStream>
#include <QUuid>
#include <QDebug>

#include <unistd.h>

CleanerService *CleanerService::instance = nullptr;

namespace {

LifecycleAuditLog::Entry makeAuditEntry(const QString &batchId, const QString &runSource,
                                        const QString &category, const QString &path,
                                        const QString &canonicalPath,
                                        LifecycleAuditLog::Action action)
{
    LifecycleAuditLog::Entry entry;
    entry.timestamp = QDateTime::currentDateTimeUtc();
    entry.batchId = batchId;
    entry.originalPath = path;
    entry.canonicalPath = canonicalPath;
    entry.action = action;
    entry.nexisVersion = QCoreApplication::applicationVersion();
    entry.runSource = runSource;
    entry.category = category;
    return entry;
}

} // namespace

CleanerService::CleanerService() : QObject(nullptr)
{
}

CleanerService *CleanerService::ins()
{
    if (!instance) {
        instance = new CleanerService;
    }
    return instance;
}

QString CleanerService::categoryName(CleanCategory cat)
{
    switch (cat) {
        case PACKAGE_CACHE:     return QObject::tr("Package Caches");
        case CRASH_REPORTS:     return QObject::tr("Crash Reports");
        case APPLICATION_LOGS:  return QObject::tr("Application Logs");
        case APPLICATION_CACHES:return QObject::tr("Application Caches");
        case TRASH:             return QObject::tr("Trash");
        case DEV_TOOL_CACHES:   return QObject::tr("Dev Tool Caches");
        case BROKEN_SYMLINKS:   return QObject::tr("Broken Symlinks");
        case BROWSER_PRIVACY:   return QObject::tr("Browser Privacy");
        case SNAP_FLATPAK_REVISIONS: return QObject::tr("Snap/Flatpak Revisions");
        case DOWNLOADS_AGED:    return QObject::tr("Old Downloads");
        case APP_PROFILES:      return QObject::tr("Application Profiles");
    }
    return QString();
}

QList<CleanerService::CleanCategory> CleanerService::allCategories()
{
    return { PACKAGE_CACHE, CRASH_REPORTS, APPLICATION_LOGS,
             APPLICATION_CACHES, TRASH, DEV_TOOL_CACHES, BROKEN_SYMLINKS,
             BROWSER_PRIVACY, SNAP_FLATPAK_REVISIONS, DOWNLOADS_AGED,
             APP_PROFILES };
}

QList<CleanerService::CleanCategory> CleanerService::safeCategories()
{
    QList<CleanCategory> categories = {
        PACKAGE_CACHE, CRASH_REPORTS, APPLICATION_LOGS,
        APPLICATION_CACHES, DEV_TOOL_CACHES, BROKEN_SYMLINKS,
    };
#ifndef Q_OS_MACOS
    categories.append(SNAP_FLATPAK_REVISIONS);
#endif
    return categories;
}

bool CleanerService::isAggressiveProfilesEnabled() const
{
    return SettingManager::ins()->getCleanerAggressiveProfilesEnabled();
}

void CleanerService::setAggressiveProfilesEnabled(bool enabled)
{
    SettingManager::ins()->setCleanerAggressiveProfilesEnabled(enabled);
}

QList<CleanerService::ExclusionEntry> CleanerService::loadExclusions()
{
    QList<ExclusionEntry> entries;
    QString json = SettingManager::ins()->getCleanerExclusions();
    QJsonArray arr = QJsonDocument::fromJson(json.toUtf8()).array();
    for (const QJsonValue &v : arr) {
        QJsonObject obj = v.toObject();
        ExclusionEntry e;
        e.type = (obj["type"].toString() == "folder") ? ExclusionEntry::Folder : ExclusionEntry::File;
        e.path = obj["path"].toString();
        if (!e.path.isEmpty())
            entries.append(e);
    }
    return entries;
}

void CleanerService::saveExclusions(const QList<ExclusionEntry> &entries)
{
    QJsonArray arr;
    for (const ExclusionEntry &e : entries) {
        QJsonObject obj;
        obj["type"] = (e.type == ExclusionEntry::Folder) ? "folder" : "file";
        obj["path"] = e.path;
        arr.append(obj);
    }
    SettingManager::ins()->setCleanerExclusions(
        QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact)));
}

void CleanerService::addExclusion(ExclusionEntry::Type type, const QString &path)
{
    QList<ExclusionEntry> entries = loadExclusions();
    for (const ExclusionEntry &e : entries) {
        if (e.path == path)
            return;
    }
    ExclusionEntry entry;
    entry.type = type;
    entry.path = path;
    entries.append(entry);
    saveExclusions(entries);
}

void CleanerService::removeExclusion(const QString &path)
{
    QList<ExclusionEntry> entries = loadExclusions();
    entries.erase(std::remove_if(entries.begin(), entries.end(),
        [&path](const ExclusionEntry &e) { return e.path == path; }),
        entries.end());
    saveExclusions(entries);
}

bool CleanerService::isExcluded(const QString &filePath, const QList<ExclusionEntry> &exclusions)
{
    QFileInfo inputInfo(filePath);
    QString canonicalInput = inputInfo.isSymLink() ? inputInfo.canonicalFilePath() : QString();

    for (const ExclusionEntry &e : exclusions) {
        QString ePath = e.path;
        QString canonicalExcl = QFileInfo(ePath).canonicalFilePath();

        if (e.type == ExclusionEntry::File) {
            if (filePath == ePath)
                return true;
            if (!canonicalExcl.isEmpty() && !canonicalInput.isEmpty() &&
                canonicalInput == canonicalExcl)
                return true;
        } else {
            if (filePath == ePath || filePath.startsWith(ePath + '/'))
                return true;
            if (!canonicalExcl.isEmpty()) {
                if (!canonicalInput.isEmpty()) {
                    if (canonicalInput == canonicalExcl ||
                        canonicalInput.startsWith(canonicalExcl + '/'))
                        return true;
                }
                if (filePath == canonicalExcl || filePath.startsWith(canonicalExcl + '/'))
                    return true;
            }
        }
    }
    return false;
}

CleanerService::ScanResult CleanerService::scan(const QList<CleanCategory> &categories)
{
    ScanResult result;
    InfoManager *im = InfoManager::ins();
    ToolManager *tmr = ToolManager::ins();
    QList<ExclusionEntry> exclusions = loadExclusions();

    // SSO-3732 / FW-05: macOS 27 returns an empty list silently when an app
    // enumerates other teams' app-container directories without Full Disk
    // Access. Probe ~/Library/Containers when application caches are part of
    // the scan; the user-facing banner is fired once per scan if the probe
    // flags a likely denial, so scheduled scans don't spam.
#ifdef Q_OS_MACOS
    bool macOSContainerProbeFired = false;
#endif

    for (CleanCategory cat : categories) {
        QFileInfoList files;
        switch (cat) {
            case PACKAGE_CACHE:
                files = tmr->getPackageCaches();
                break;
            case CRASH_REPORTS:
                files = im->getCrashReports();
                break;
            case APPLICATION_LOGS:
                files = im->getAppLogs();
                break;
            case APPLICATION_CACHES:
                files = im->getAppCaches();
#ifdef Q_OS_MACOS
                if (!macOSContainerProbeFired && macOSContainerAccessProbablyDenied()) {
                    emit accessNeededDetected(accessNeededMessage(), accessNeededDeepLink());
                    macOSContainerProbeFired = true;
                }
#endif
                break;
            case DEV_TOOL_CACHES:
                files = im->getDevToolCaches();
                break;
            case BROKEN_SYMLINKS:
                files = im->getBrokenSymlinks();
                break;
            case BROWSER_PRIVACY:
                files = im->getBrowserPrivacyArtifacts();
                break;
            case SNAP_FLATPAK_REVISIONS: {
                // Stale snap revisions are real files — convert to QFileInfoList
                QList<StaleSnapRevision> snapRevs = tmr->getStaleSnapRevisions();
                for (const StaleSnapRevision &rev : snapRevs) {
                    QFileInfo fi(rev.filePath);
                    if (fi.exists())
                        files.append(fi);
                }
                // Unused flatpak runtimes — attempt to find their install directories
                QStringList flatpakRefs = tmr->getUnusedFlatpakRuntimes();
                for (const QString &ref : flatpakRefs) {
                    // Flatpak installs runtimes under /var/lib/flatpak/runtime/<ref-parts>
                    // Use the ref as a display-only entry with its first component as dir
                    QString runtimeDir = "/var/lib/flatpak/runtime/" + ref.section('/', 0, 0);
                    QFileInfo fi(runtimeDir);
                    if (fi.exists())
                        files.append(fi);
                }
                break;
            }
            case TRASH: {
                // GH#182: include all trash roots — home trash plus any
                // per-volume .Trash-$uid/.Trash/$uid dirs on mounted FSes.
                for (const QString &trashPath : trashRoots()) {
                    QFileInfo fi(trashPath);
                    if (fi.exists())
                        files.append(fi);
                }
                break;
            }
            case DOWNLOADS_AGED: {
                // FR-113: walk the user's configured Downloads folder and
                // keep only entries older than N days. Respects the same
                // CleanerExclusions filter below.
                SettingManager *sm = SettingManager::ins();
                if (!sm->getDownloadsAutoCleanEnabled())
                    break;
                const QString dir = sm->getDownloadsAutoCleanPath();
                const int days = sm->getDownloadsAutoCleanDays();
                if (dir.isEmpty() || days <= 0)
                    break;
                const QDateTime cutoff = QDateTime::currentDateTime().addDays(-days);
                const QFileInfoList entries = QDir(dir).entryInfoList(
                    QDir::Files | QDir::NoDotAndDotDot | QDir::NoSymLinks);
                for (const QFileInfo &fi : entries) {
                    if (fi.lastModified() < cutoff)
                        files.append(fi);
                }
                break;
            }
            case APP_PROFILES: {
                // FW-12: data-driven category. Combines all profile-expanded
                // paths (gated by the aggressive toggle and the exclusions
                // engine below) into a single QFileInfoList.
                CleaningProfilesService *cps = CleaningProfilesService::ins();
                const auto profiles = cps->loadAll();
                const bool allowAggressive = isAggressiveProfilesEnabled();
                files = cps->scan(profiles, allowAggressive,
                                  [&](const QString &p) {
                                      return isExcluded(p, exclusions);
                                  });
                break;
            }
        }

        if (!exclusions.isEmpty() && cat != TRASH) {
            QFileInfoList filtered;
            for (const QFileInfo &fi : files) {
                if (!isExcluded(fi.absoluteFilePath(), exclusions))
                    filtered.append(fi);
            }
            files = filtered;
        }

        result.categoryFiles[cat] = files;

        for (const QFileInfo &fi : files) {
            result.totalSize += FileUtil::getFileSize(fi.absoluteFilePath());
        }
    }

    // FR-114: record per-category sizes for the trend sparkline on the
    // System Cleaner page. Done once per scan.
    persistScanTotals(result);

    return result;
}

void CleanerService::persistScanTotals(const ScanResult &result)
{
    constexpr int MAX_SAMPLES = 20;
    SettingManager *sm = SettingManager::ins();
    QJsonObject root = QJsonDocument::fromJson(
        sm->getCleanerCategoryTrends().toUtf8()).object();

    const qint64 now = QDateTime::currentSecsSinceEpoch();

    for (auto it = result.categoryFiles.constBegin();
         it != result.categoryFiles.constEnd(); ++it) {
        const CleanCategory cat = it.key();

        // Sum bytes for this category.
        quint64 catBytes = 0;
        for (const QFileInfo &fi : it.value())
            catBytes += FileUtil::getFileSize(fi.absoluteFilePath());

        const QString key = QString::number(static_cast<int>(cat));
        QJsonArray samples = root.value(key).toArray();
        QJsonObject point;
        point.insert("t", QJsonValue(now));
        point.insert("b", QJsonValue(static_cast<qint64>(catBytes)));
        samples.append(point);

        while (samples.size() > MAX_SAMPLES)
            samples.removeFirst();

        root.insert(key, samples);
    }

    sm->setCleanerCategoryTrends(
        QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact)));
}

QList<CleanerService::TrendPoint> CleanerService::getCategoryTrend(CleanCategory cat) const
{
    QList<TrendPoint> out;
    SettingManager *sm = SettingManager::ins();
    const QJsonObject root = QJsonDocument::fromJson(
        sm->getCleanerCategoryTrends().toUtf8()).object();
    const QJsonArray samples = root.value(QString::number(static_cast<int>(cat))).toArray();
    out.reserve(samples.size());
    for (const QJsonValue &v : samples) {
        const QJsonObject obj = v.toObject();
        TrendPoint p;
        p.timestampSecs = obj.value("t").toVariant().toLongLong();
        p.bytes = static_cast<quint64>(obj.value("b").toVariant().toLongLong());
        out.append(p);
    }
    return out;
}

CleanerService::CleanResult CleanerService::clean(const QList<CleanCategory> &categories, int minFileAgeSecs)
{
    return cleanImpl(categories, minFileAgeSecs, defaultRunSource());
}

CleanerService::CleanResult CleanerService::cleanImpl(const QList<CleanCategory> &categories,
                                                      int minFileAgeSecs, const QString &runSource)
{
    CleanResult result;
    result.timestamp = QDateTime::currentDateTime();
    ToolManager *tmr = ToolManager::ins();

    ScanResult scanResult = scan(categories);

    // FR-112: take a snapshot before we start deleting, if the user opted in.
    maybeTakeSnapshot(categories);

    // SSO-27097: every category of this clean lands in one audit-log run.
    AuditRun run = newAuditRun(runSource);

    // SSO-29426: root-owned paths and stale snap revisions from every
    // category are collected here and removed with ONE elevated call after
    // the loop, instead of one pkexec / osascript prompt per category.
    QStringList deferredRootPaths;
    QList<StaleSnapRevision> deferredSnaps;

    for (CleanCategory cat : categories) {
        quint64 catBytes = 0;
        run.category = categoryName(cat);

        if (cat == TRASH) {
            catBytes = cleanTrashImpl(run);
            result.skipped.append(lastSkipped());
        } else if (cat == SNAP_FLATPAK_REVISIONS) {
            // Special-case: use package manager commands, not file deletion
            for (const QFileInfo &fi : scanResult.categoryFiles[cat])
                catBytes += FileUtil::getFileSize(fi.absoluteFilePath());
            deferredSnaps.append(tmr->getStaleSnapRevisions());
            tmr->removeUnusedFlatpakRuntimes();
        } else {
            QStringList paths;
            for (const QFileInfo &fi : scanResult.categoryFiles[cat]) {
                paths << fi.absoluteFilePath();
            }
            // FR-113: DOWNLOADS_AGED moves files to Trash rather than rm -rf
            // so the user can recover them if they were wrong about the age
            // threshold.
            const bool moveToTrashInstead = (cat == DOWNLOADS_AGED);
            catBytes = cleanFilesImpl(paths, minFileAgeSecs, moveToTrashInstead, run,
                                     &deferredRootPaths);
            // SSO-3732 / FW-05: roll up the per-call policy-denial count so a
            // scheduled clean's CleanResult exposes it for the cleaning log
            // and any downstream reporting. The signal is already emitted
            // from cleanFiles() for live UI consumers.
            result.accessDeniedPaths += lastAccessDeniedCount();
            result.skipped.append(lastSkipped());
        }

        result.categoryBreakdown[cat] = catBytes;
        result.totalBytesFreed += catBytes;
    }

    runElevatedBatch(deferredRootPaths, deferredSnaps);

    LifecycleAuditLog::prune();
    return result;
}

CleanerService::AuditRun CleanerService::newAuditRun(const QString &runSource) const
{
    return {QUuid::createUuid().toString(QUuid::WithoutBraces), runSource, QString()};
}

QString CleanerService::defaultRunSource() const
{
    return HeadlessUtil::isHeadlessArguments(QCoreApplication::arguments())
        ? LifecycleAuditLog::RunSource::Headless
        : LifecycleAuditLog::RunSource::Interactive;
}

QStringList CleanerService::trashRoots() const
{
    QStringList roots;

#ifdef Q_OS_MACOS
    roots << QDir::homePath() + "/.Trash";
#else
    // Home trash (XDG base, always present even when empty)
    roots << QDir::homePath() + "/.local/share/Trash";

    // Per-volume trash directories — FreeDesktop Trash Specification § 1.2.
    // Each mounted volume may have a .Trash-$uid/ sibling at its root
    // (.Trash/$uid/ is the sticky-bit variant; both are checked).
    const QString uidStr = QString::number(static_cast<uint>(geteuid()));
    for (const QStorageInfo &vol : QStorageInfo::mountedVolumes()) {
        if (!vol.isValid() || !vol.isReady())
            continue;
        const QString mp = vol.rootPath();
        // Skip root (covered by home trash) and virtual/pseudo mounts.
        if (mp.isEmpty() || mp == "/")
            continue;
        if (mp.startsWith("/proc") || mp.startsWith("/sys") ||
            mp.startsWith("/dev")  || mp.startsWith("/run") ||
            mp.startsWith("/snap") || vol.device().startsWith("/dev/loop"))
            continue;

        // $topdir/.Trash-$uid/
        const QString trashUid = mp + "/.Trash-" + uidStr;
        if (QDir(trashUid).exists())
            roots << trashUid;

        // $topdir/.Trash/$uid/
        const QString trashSticky = mp + "/.Trash/" + uidStr;
        if (QDir(trashSticky).exists())
            roots << trashSticky;
    }
#endif

    return roots;
}

QStringList CleanerService::getTrashRoots() const
{
    return trashRoots();
}

quint64 CleanerService::cleanTrash()
{
    AuditRun run = newAuditRun(defaultRunSource());
    run.category = categoryName(TRASH);
    const quint64 freed = cleanTrashImpl(run);
    LifecycleAuditLog::prune();
    return freed;
}

quint64 CleanerService::cleanTrashImpl(const AuditRun &run)
{
    quint64 totalSizeBefore = 0;
    mLastSkipped.clear();
    QList<LifecycleAuditLog::Entry> auditEntries;

    // Bytes in entries skipForSafety() left in place, so the audit entry for
    // a Trash root only claims what was actually emptied.
    quint64 skippedBytes = 0;
    auto emptyDir = [this, &skippedBytes](const QString &dirPath) {
        QDir dir(dirPath);
        if (!dir.exists())
            return;
        for (const QFileInfo &entry : dir.entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot)) {
            if (skipForSafety(entry.absoluteFilePath(), nullptr)) {
                skippedBytes += FileUtil::getFileSize(entry.absoluteFilePath());
                continue;
            }
            if (entry.isSymLink()) {
                QFile::remove(entry.absoluteFilePath());
            } else if (entry.isDir()) {
                QDir(entry.absoluteFilePath()).removeRecursively();
            } else {
                QFile::remove(entry.absoluteFilePath());
            }
        }
    };

    for (const QString &trashPath : trashRoots()) {
        const quint64 rootSize = FileUtil::getFileSize(trashPath);
        totalSizeBefore += rootSize;
        skippedBytes = 0;
#ifdef Q_OS_MACOS
        emptyDir(trashPath);
#else
        emptyDir(trashPath + "/files");
        emptyDir(trashPath + "/info");
#endif
        // Emptying Trash is permanent and not restorable, so it is recorded
        // as one entry per Trash root rather than one per trashed item.
        if (rootSize > skippedBytes) {
            LifecycleAuditLog::Entry entry = makeAuditEntry(
                run.batchId, run.runSource, run.category, trashPath,
                QFileInfo(trashPath).canonicalFilePath(),
                LifecycleAuditLog::Action::PermanentlyDeleted);
            entry.sizeBytes = rootSize - skippedBytes;
            auditEntries << entry;
        }
    }

    for (const SkippedPath &skip : std::as_const(mLastSkipped)) {
        LifecycleAuditLog::Entry entry = makeAuditEntry(
            run.batchId, run.runSource, run.category, skip.path,
            QFileInfo(skip.path).canonicalFilePath(), LifecycleAuditLog::Action::Skipped);
        entry.skipReason = skipReasonText(skip);
        auditEntries << entry;
    }
    LifecycleAuditLog::appendAll(auditEntries);

    return totalSizeBefore;
}

quint64 CleanerService::cleanFiles(const QStringList &paths, int minFileAgeSecs,
                                     bool moveToTrashInstead)
{
    const AuditRun run = newAuditRun(defaultRunSource());
    const quint64 freed = cleanFilesImpl(paths, minFileAgeSecs, moveToTrashInstead, run);
    LifecycleAuditLog::prune();
    return freed;
}

quint64 CleanerService::cleanBatch(const QStringList &paths,
                                   const QList<StaleSnapRevision> &snapRevisions,
                                   int minFileAgeSecs)
{
    const AuditRun run = newAuditRun(defaultRunSource());
    QStringList deferredRootPaths;
    const quint64 freed = cleanFilesImpl(paths, minFileAgeSecs, /*moveToTrashInstead=*/false,
                                         run, &deferredRootPaths);
    runElevatedBatch(deferredRootPaths, snapRevisions);
    LifecycleAuditLog::prune();
    return freed;
}

quint64 CleanerService::cleanFilesImpl(const QStringList &paths, int minFileAgeSecs,
                                       bool moveToTrashInstead, const AuditRun &run,
                                       QStringList *deferredRootPaths)
{
    quint64 totalFreed = 0;
    QDateTime cutoff;
    if (minFileAgeSecs > 0) {
        cutoff = QDateTime::currentDateTime().addSecs(-minFileAgeSecs);
    }

    // SSO-3732 / FW-05: reset the per-call counter that removeFile() and the
    // recursive helper bump on policy denial so accessNeededDetected fires
    // exactly once per cleanFiles() invocation and CleanResult bookkeeping
    // (populated by clean()) reflects this call only.
    mLastAccessDeniedCount = 0;
    mLastSkipped.clear();

    // SSO-27095: one gate per call so each owning app's process is probed at
    // most once, however many of its paths are in the batch.
    const std::unique_ptr<AppInUseGate> gate = makeAppInUseGate();

    // WI-08 / audit H9: load exclusions once and re-check at every depth so
    // an excluded child inside a scanned directory survives. scan() filters
    // only the top level, which means without this guard a recursive directory
    // walk would delete excluded files that the user explicitly protected.
    const QList<ExclusionEntry> exclusions = loadExclusions();

    QStringList filesToRemove;
    // SSO-3732: per-file size cache so we only count bytes for paths that
    // actually got deleted. Previously the loop pre-credited every queued
    // file's size and relied on the elevated branch to make the deletion
    // happen — under macOS 27 TCC the user-branch QFile::remove can fail
    // silently, so "freed" must follow successful removal calls.
    QMap<QString, quint64> queuedSize;

    // SSO-27097: what actually happened to each top-level path, for the audit
    // log. Only confirmed removals land here, mirroring the bytes accounting.
    QMap<QString, quint64> freedByPath;
    QMap<QString, QString> trashedTo;
    QMap<QString, QString> canonicalOf;

    for (const QString &path : paths) {
        QFileInfo fi(path);

        if (isExcluded(fi.absoluteFilePath(), exclusions))
            continue;

        // SSO-27095: canonical-path deny-list + running-app gate. Applied
        // before any removal so a denied or in-use path is reported, not
        // deleted, whichever branch below would have handled it.
        if (skipForSafety(path, gate.get()))
            continue;
        canonicalOf.insert(path, fi.canonicalFilePath());

        // SSO-3370: for the recursive-delete path, a directory's own mtime
        // carries no useful signal — a cache dir we just wrote to looks
        // "recent" even though its aged children should still be cleaned.
        // removeDirContentsRespectingExclusions() applies the cutoff per child,
        // so always recurse into directories regardless of their own mtime.
        // The trash-wholesale path (moveToTrashInstead) keeps the original
        // top-level gate because it moves the whole tree at once.
        const bool willRecurse = fi.isDir() && !moveToTrashInstead;
        if (minFileAgeSecs > 0 && !willRecurse && fi.lastModified() > cutoff) {
            continue;
        }

        if (moveToTrashInstead) {
            // FR-113: DOWNLOADS_AGED path. QFile::moveToTrash preserves
            // the filesystem's "Put Back" metadata on both macOS
            // (NSFileManager trashItemAtURL:) and Linux (XDG trash spec).
            const quint64 size = FileUtil::getFileSize(path);
            QString trashedPath;
            if (!QFile::moveToTrash(path, &trashedPath)) {
                qWarning() << "cleanFiles: moveToTrash failed for" << path;
                continue;   // don't count bytes we didn't actually move.
            }
            totalFreed += size;
            freedByPath.insert(path, size);
            trashedTo.insert(path, trashedPath);
        } else if (fi.isSymLink()) {
            const quint64 size = FileUtil::getFileSize(path);
            const FileRemoval outcome = removeFile(path);
            if (outcome == FileRemoval::Removed) {
                totalFreed += size;
                freedByPath.insert(path, size);
            } else if (outcome == FileRemoval::AccessDeniedByPolicy) {
                ++mLastAccessDeniedCount;
            }
        } else if (fi.isDir()) {
            const quint64 dirFreed = removeDirContentsRespectingExclusions(
                path, exclusions, minFileAgeSecs, cutoff, *gate);
            totalFreed += dirFreed;
            if (dirFreed > 0)
                freedByPath.insert(path, dirFreed);
        } else {
            filesToRemove << path;
            queuedSize.insert(path, FileUtil::getFileSize(path));
        }
    }

    if (!filesToRemove.isEmpty() && !moveToTrashInstead) {
        // SSO-3399: split user-owned files (we can remove them as the current
        // user) from system files that genuinely need root, so a clean operation
        // on cache directories does not pop a pkexec prompt for paths the user
        // can delete themselves. Root-owned paths are routed through the
        // overridable removeElevated() seam (SSO-3370) so the privileged branch
        // remains testable without root and keeps the `--` end-of-options guard.
        QStringList userPaths;
        QStringList rootPaths;
        for (const QString &path : std::as_const(filesToRemove)) {
            if (currentUserOwns(path)) {
                userPaths << path;
            } else {
                rootPaths << path;
            }
        }
        for (const QString &p : std::as_const(userPaths)) {
            // SSO-3732: route through removeFile() so a TCC-denied path in
            // ~/Library/Containers is counted as access-denied rather than
            // silently logged. Bytes only credit on a confirmed Removed.
            const FileRemoval outcome = removeFile(p);
            if (outcome == FileRemoval::Removed) {
                totalFreed += queuedSize.value(p, 0);
                freedByPath.insert(p, queuedSize.value(p, 0));
            } else if (outcome == FileRemoval::AccessDeniedByPolicy) {
                ++mLastAccessDeniedCount;
            } else {
                qWarning() << "cleanFiles: removeFile failed for" << p;
            }
        }
        if (!rootPaths.isEmpty()) {
            // The elevated branch runs `rm -rf --` as root and bypasses TCC,
            // so we credit those bytes here. removeElevated() itself doesn't
            // return per-path status; pre-credit the queued size as before.
            if (deferredRootPaths)
                deferredRootPaths->append(rootPaths);   // SSO-29426: elevated once by the caller
            else
                removeElevated(rootPaths);
            for (const QString &p : std::as_const(rootPaths)) {
                totalFreed += queuedSize.value(p, 0);
                freedByPath.insert(p, queuedSize.value(p, 0));
            }
        }
    }

    // SSO-27097: one entry per top-level path touched — removed, or left in
    // place by a safety gate. Metadata only; the log never sees file contents.
    QList<LifecycleAuditLog::Entry> auditEntries;
    for (auto it = freedByPath.cbegin(); it != freedByPath.cend(); ++it) {
        const bool trashed = trashedTo.contains(it.key());
        LifecycleAuditLog::Entry entry = makeAuditEntry(
            run.batchId, run.runSource, run.category, it.key(), canonicalOf.value(it.key()),
            trashed ? LifecycleAuditLog::Action::MovedToTrash
                    : LifecycleAuditLog::Action::PermanentlyDeleted);
        entry.trashDestination = trashedTo.value(it.key());
        entry.sizeBytes = it.value();
        auditEntries << entry;
    }
    for (const SkippedPath &skip : std::as_const(mLastSkipped)) {
        LifecycleAuditLog::Entry entry = makeAuditEntry(
            run.batchId, run.runSource, run.category, skip.path,
            QFileInfo(skip.path).canonicalFilePath(), LifecycleAuditLog::Action::Skipped);
        entry.skipReason = skipReasonText(skip);
        auditEntries << entry;
    }
    LifecycleAuditLog::appendAll(auditEntries);

    // SSO-3732 / FW-05: surface the policy-denial signal once per cleanFiles
    // call so the cleaner page can post the actionable "Grant Full Disk
    // Access" banner instead of a silent no-op result. macOS-only because the
    // message and the Privacy & Security deep link are Darwin-specific;
    // Linux still tracks the count in lastAccessDeniedCount() for callers
    // that want to react locally, but does not surface the macOS banner.
#ifdef Q_OS_MACOS
    if (mLastAccessDeniedCount > 0) {
        emit accessNeededDetected(accessNeededMessage(), accessNeededDeepLink());
    }
#endif

    return totalFreed;
}

quint64 CleanerService::removeDirContentsRespectingExclusions(
    const QString &dirPath,
    const QList<ExclusionEntry> &exclusions,
    int minFileAgeSecs,
    const QDateTime &cutoff,
    AppInUseGate &gate)
{
    quint64 freed = 0;
    QDir dir(dirPath);
    const QFileInfoList entries = dir.entryInfoList(
        QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);

    for (const QFileInfo &entry : entries) {
        const QString entryPath = entry.absoluteFilePath();

        // WI-08 fix: exclusion + age cutoff must be enforced at every depth,
        // not just on the top-level entry that scan() filtered.
        if (isExcluded(entryPath, exclusions))
            continue;
        if (minFileAgeSecs > 0 && entry.lastModified() > cutoff)
            continue;

        // SSO-27095: re-checked at every depth — a symlink inside an
        // otherwise-safe directory can resolve into a denied location, and a
        // broad directory can contain an open app's profile.
        if (skipForSafety(entryPath, &gate))
            continue;

        if (entry.isSymLink()) {
            const quint64 size = FileUtil::getFileSize(entryPath);
            const FileRemoval outcome = removeFile(entryPath);
            if (outcome == FileRemoval::Removed)
                freed += size;
            else if (outcome == FileRemoval::AccessDeniedByPolicy)
                ++mLastAccessDeniedCount;
        } else if (entry.isDir()) {
            freed += removeDirContentsRespectingExclusions(
                entryPath, exclusions, minFileAgeSecs, cutoff, gate);
            // If the recursive walk emptied the directory, remove the now-empty
            // shell so a scanned cache directory does not linger.
            QDir sub(entryPath);
            if (sub.isEmpty(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot))
                sub.rmdir(".");
        } else {
            const quint64 size = FileUtil::getFileSize(entryPath);
            const FileRemoval outcome = removeFile(entryPath);
            if (outcome == FileRemoval::Removed)
                freed += size;
            else if (outcome == FileRemoval::AccessDeniedByPolicy)
                ++mLastAccessDeniedCount;
        }
    }

    return freed;
}

bool CleanerService::skipForSafety(const QString &path, AppInUseGate *gate)
{
    if (!LifecycleDenyList::isSafeForCleaning(path)) {
        mLastSkipped.append(SkippedPath{path, SkippedPath::ProtectedLocation, QString()});
        qWarning() << "CleanerService: skipped protected location:" << path;
        return true;
    }
    if (gate) {
        const QString app = gate->runningOwnerOf(path);
        if (!app.isEmpty()) {
            mLastSkipped.append(SkippedPath{path, SkippedPath::AppRunning, app});
            qWarning() << "CleanerService: skipped" << path << "—" << app << "is running";
            return true;
        }
    }
    return false;
}

QString CleanerService::skipReasonText(const SkippedPath &skip)
{
    switch (skip.reason) {
    case SkippedPath::AppRunning:
        return QObject::tr("%1 is running — close it and clean again").arg(skip.app);
    case SkippedPath::ProtectedLocation:
        return QObject::tr("Protected system location");
    }
    return QString();
}

std::unique_ptr<AppInUseGate> CleanerService::makeAppInUseGate() const
{
    return std::make_unique<AppInUseGate>();
}

bool CleanerService::currentUserOwns(const QString &path) const
{
    return QFileInfo(path).ownerId() == static_cast<uint>(geteuid());
}

// SSO-3732 / FW-05: see header. QFile::error() conflates "remove failed" with
// "removal refused by the OS", so we have to look at the error string. macOS
// surfaces TCC denial as EPERM ("Operation not permitted") and POSIX
// permission errors as EACCES ("Permission denied"); both map to a policy
// outcome here. Anything else (file already gone, ENOENT mid-walk, ENOSPC,
// etc.) stays NotRemoved so we don't pop the access-needed banner on
// generic noise.
CleanerService::FileRemoval CleanerService::removeFile(const QString &path)
{
    QFile f(path);
    if (f.remove())
        return FileRemoval::Removed;

    const QFile::FileError err = f.error();
    if (err == QFile::PermissionsError || err == QFile::RemoveError) {
        const QString errStr = f.errorString();
        if (errStr.contains(QStringLiteral("Operation not permitted"), Qt::CaseInsensitive)
            || errStr.contains(QStringLiteral("Permission denied"), Qt::CaseInsensitive)) {
            return FileRemoval::AccessDeniedByPolicy;
        }
    }
    return FileRemoval::NotRemoved;
}

bool CleanerService::macOSContainerAccessProbablyDenied() const
{
#ifdef Q_OS_MACOS
    // macOS 27 silently returns an empty enumeration when TCC denies
    // cross-team app-container access. A populated ~/Library/Containers is
    // the normal state on any active install (Nexis itself has a container
    // entry there), so "exists but empty" is a strong-enough fingerprint to
    // proactively surface the access-needed banner without false positives
    // on a brand-new account.
    const QString containers = QDir::homePath() + QStringLiteral("/Library/Containers");
    QDir dir(containers);
    if (!dir.exists())
        return false;
    const QFileInfoList entries = dir.entryInfoList(
        QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
    return entries.isEmpty();
#else
    return false;
#endif
}

QString CleanerService::accessNeededDeepLink()
{
#ifdef Q_OS_MACOS
    // macOS 13+ System Settings deep link for Privacy & Security → Full
    // Disk Access. Older macOS releases (12 and earlier) intentionally
    // ignore the URI and fall back to opening System Settings at the top
    // level, which is acceptable for a 27-targeted fix.
    return QStringLiteral(
        "x-apple.systempreferences:com.apple.settings.PrivacySecurity.extension?Privacy_AllFiles");
#else
    return QString();
#endif
}

QString CleanerService::accessNeededMessage()
{
    return QObject::tr(
        "macOS blocked access to some app data while cleaning. To clean those "
        "caches, grant Nexis Full Disk Access in System Settings → Privacy & "
        "Security, then re-run the cleaner.");
}

void CleanerService::removeElevated(const QStringList &paths)
{
    // `--` is required so any pathname that begins with `-` (e.g. a maliciously
    // named file `-rf`) is not parsed by rm as an additional option flag.
    QStringList args;
    args << "-rf" << "--";
    args.append(paths);
    const ExecResult result = CommandUtil::sudoExecWithStatus("rm", args);
    if (!result.ok())
        qWarning() << "CleanerService: elevated rm -rf failed:" << result.error;
}

QStringList CleanerService::buildElevatedBatchArgs(const QStringList &rmPaths,
                                                   const QList<StaleSnapRevision> &snapRevisions)
{
    QStringList script;
    script << QStringLiteral("rc=0");
    if (!rmPaths.isEmpty()) {
        // Paths ride as positional parameters ($@), never inside the script
        // text, so nothing a file name contains can reach the shell parser.
        script << QStringLiteral("rm -rf -- \"$@\" || rc=1");
    }
    for (const StaleSnapRevision &rev : snapRevisions) {
        if (rev.name.isEmpty() || rev.revision.isEmpty() || rev.name.startsWith(QLatin1Char('-')))
            continue;
        script << QStringLiteral("snap remove %1 --revision=%2 || rc=1")
                      .arg(CommandUtil::shellQuoteSingle(rev.name),
                           CommandUtil::shellQuoteSingle(rev.revision));
    }
    script << QStringLiteral("exit $rc");

    QStringList args;
    args << QStringLiteral("-c") << script.join(QStringLiteral(" ; ")) << QStringLiteral("sh");
    args.append(rmPaths);
    return args;
}

void CleanerService::runElevatedBatch(const QStringList &rmPaths,
                                      const QList<StaleSnapRevision> &snapRevisions)
{
    if (rmPaths.isEmpty() && snapRevisions.isEmpty())
        return;
    if (snapRevisions.isEmpty()) {
        removeElevated(rmPaths);
        return;
    }
    const ExecResult result = CommandUtil::sudoExecWithStatus(
        "sh", buildElevatedBatchArgs(rmPaths, snapRevisions));
    if (!result.ok())
        qWarning() << "CleanerService: elevated batch clean failed:" << result.error;
}

void CleanerService::maybeTakeSnapshot(const QList<CleanCategory> &categories)
{
    if (!SettingManager::ins()->getPreCleanSnapshotEnabled())
        return;

    SnapshotService *svc = SnapshotService::ins();
    if (!svc->isAvailable()) {
        qWarning() << "CleanerService: snapshot enabled but tool unavailable — skipping";
        emit snapshotSkipped(svc->unavailableMessage());
        return;
    }

    QStringList catNames;
    catNames.reserve(categories.size());
    for (CleanCategory cat : categories)
        catNames << categoryName(cat);

    const QString reason = QStringLiteral("Nexis pre-clean: %1").arg(catNames.join(", "));
    const QString toolName = svc->toolDisplayName();
    if (svc->takeSnapshot(reason))
        emit snapshotTaken(toolName);
    else
        emit snapshotSkipped(tr("Restore point via %1 failed. The clean continued without one.").arg(toolName));
}

CleanerService::CleanResult CleanerService::cleanSchedule(const QString &scheduleId)
{
    SettingManager *sm = SettingManager::ins();
    QJsonArray schedules = QJsonDocument::fromJson(sm->getSchedules().toUtf8()).array();

    QJsonObject found;
    int foundIdx = -1;
    for (int i = 0; i < schedules.size(); ++i) {
        QJsonObject obj = schedules[i].toObject();
        if (obj["id"].toString() == scheduleId) {
            found = obj;
            foundIdx = i;
            break;
        }
    }

    if (foundIdx == -1) {
        qWarning() << "CleanerService: schedule not found:" << scheduleId;
        return CleanResult();
    }

    // SSO-3369 / A2: systemd schedules trigger daily; enforce the
    // every-N-days cadence in-process so cron/launchd and systemd agree.
    {
        auto freq = static_cast<ScheduleManager::Frequency>(
            found.value("frequency").toInt(ScheduleManager::Weekly));
        int everyNDays = found.value("everyNDays").toInt(0);
        QDateTime lastRun;
        const QString lastRunStr = found.value("lastRun").toString();
        if (!lastRunStr.isEmpty())
            lastRun = QDateTime::fromString(lastRunStr, Qt::ISODate);

        if (ScheduleManager::isEveryNDaysGateBlocked(
                freq, everyNDays, lastRun, QDateTime::currentDateTime())) {
            qInfo().nospace() << "CleanerService: every-N-days gate skipped clean for "
                              << scheduleId << " (lastRun=" << lastRunStr
                              << ", everyNDays=" << everyNDays << ")";
            return CleanResult();
        }
    }

    QList<CleanCategory> categories;
    QJsonArray cats = found["categories"].toArray();
    for (const QJsonValue &v : cats) {
        categories.append(static_cast<CleanCategory>(v.toInt()));
    }

    int minAge = found.value("minFileAgeSecs").toInt(86400);
    QString scheduleName = found["name"].toString();

    bool dryRunCompleted = found.value("dryRunCompleted").toBool(false);

    if (!dryRunCompleted) {
        ScanResult scanResult = scan(categories);

        found["dryRunCompleted"] = true;
        found["lastRun"] = QDateTime::currentDateTime().toString(Qt::ISODate);
        schedules[foundIdx] = found;
        sm->setSchedules(QString(QJsonDocument(schedules).toJson(QJsonDocument::Compact)));

        CleanResult dryResult;
        dryResult.timestamp = QDateTime::currentDateTime();
        dryResult.scheduleName = scheduleName + " (dry run)";
        dryResult.totalBytesFreed = scanResult.totalSize;
        logCleanResult(dryResult);
        return dryResult;
    }

    emit cleaningStarted(scheduleName);

    CleanResult result = cleanImpl(categories, minAge, LifecycleAuditLog::RunSource::Scheduled);
    result.scheduleName = scheduleName;

    found["lastRun"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    found["lastBytesFreed"] = static_cast<qint64>(result.totalBytesFreed);
    schedules[foundIdx] = found;
    sm->setSchedules(QString(QJsonDocument(schedules).toJson(QJsonDocument::Compact)));

    logCleanResult(result);
    emit cleaningFinished(result);

    return result;
}

void CleanerService::logCleanResult(const CleanResult &result)
{
    QString logPath = SettingManager::ins()->getConfigPath() + "/clean_history.log";
    QFile logFile(logPath);
    if (!logFile.open(QIODevice::Append | QIODevice::Text))
        return;

    QTextStream stream(&logFile);
    QString ts = result.timestamp.toString("yyyy-MM-dd HH:mm:ss");

    QStringList catNames;
    for (auto it = result.categoryBreakdown.constBegin(); it != result.categoryBreakdown.constEnd(); ++it) {
        catNames << categoryName(it.key());
    }

    stream << QString("[%1] Schedule: %2 | Categories: %3 | Cleaned: %4 (%5 files)\n")
              .arg(ts, result.scheduleName, catNames.join(", "),
                   FormatUtil::formatBytes(result.totalBytesFreed),
                   QString::number(result.totalFilesRemoved));

    // SSO-27095: a headless/scheduled run has no UI, so the history log is
    // where a user finds out why something was left in place.
    for (const SkippedPath &skip : result.skipped)
        stream << QString("[%1]   Skipped: %2 (%3)\n").arg(ts, skip.path, skipReasonText(skip));
}
