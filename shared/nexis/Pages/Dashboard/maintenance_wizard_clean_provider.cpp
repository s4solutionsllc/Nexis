#include "maintenance_wizard_clean_provider.h"

#include <Managers/tool_manager.h>

#include <QFileInfo>
#include <QObject>

MaintenanceWizardCleanProvider::MaintenanceWizardCleanProvider(
    const CleanerService::ScanResult &scanResult,
    const QList<CleanerService::CleanCategory> &safeCategories,
    CleanerService *cleanerService,
    ToolManager *toolManager,
    const QList<StaleSnapRevision> &snapRevisions)
    : mScanResult(scanResult)
    , mSafeCategories(safeCategories)
    , mCleanerService(cleanerService)
    , mToolManager(toolManager)
    , mSnapRevisions(snapRevisions)
{}

void MaintenanceWizardCleanProvider::scan(
    QAtomicInt *cancelled,
    const std::function<void(const TrustSafetyActionItem &)> &itemFound)
{
    int idCounter = 0;
    for (CleanerService::CleanCategory cat : mSafeCategories) {
        const QFileInfoList &files = mScanResult.categoryFiles.value(cat);
        if (files.isEmpty())
            continue;

        const QString catId    = QString::number(static_cast<int>(cat));
        const QString catLabel = CleanerService::categoryName(cat);

        for (const QFileInfo &fi : files) {
            if (cancelled && cancelled->loadRelaxed())
                return;

            TrustSafetyActionItem item;
            item.id              = QStringLiteral("%1-%2").arg(catId).arg(idCounter++);
            item.label           = fi.fileName();
            item.description     = QObject::tr("Safe to remove: %1 in %2").arg(fi.fileName(), catLabel);
            item.command         = fi.absoluteFilePath();
            item.categoryId      = catId;
            item.categoryLabel   = catLabel;
            item.riskTier        = TrustSafetyActionItem::RiskTier::Standard;
            item.estimatedSizeBytes = fi.isDir() ? 0 : fi.size();
            itemFound(item);
        }
    }
}

void MaintenanceWizardCleanProvider::beginExecution(const QList<TrustSafetyActionItem> &items,
                                                    bool dryRun)
{
    mBatchRemovedPaths.clear();
    mBatchSkippedPaths.clear();
    mBatchSnapSizes.clear();
    mBatchFlatpakPaths.clear();

    // A dry run never touches anything, so it never elevates (and never asks
    // for a password).
    if (dryRun || !mCleanerService)
        return;

    const QString snapCatId = QString::number(
        static_cast<int>(CleanerService::SNAP_FLATPAK_REVISIONS));

    // Split the selection. SNAP_FLATPAK_REVISIONS entries that map to a stale
    // snap revision go to `snap remove` (never `rm` — deleting a mounted
    // squashfs behind snapd's back is not how snaps are removed); the other
    // entries in that category are unused-Flatpak runtime directories, which
    // the flatpak tool removes. Everything else is a plain path.
    QStringList plainPaths;
    QStringList snapCandidates;
    QStringList flatpakPaths;
    for (const TrustSafetyActionItem &item : items) {
        if (item.categoryId == snapCatId) {
            if (item.command.endsWith(QLatin1String(".snap")))
                snapCandidates << item.command;
            else
                flatpakPaths << item.command;
        } else {
            plainPaths << item.command;
        }
    }

    QList<StaleSnapRevision> revisions;
    if (!snapCandidates.isEmpty()) {
        const QList<StaleSnapRevision> known =
            !mSnapRevisions.isEmpty() ? mSnapRevisions
            : (mToolManager ? mToolManager->getStaleSnapRevisions() : QList<StaleSnapRevision>());
        for (const QString &path : std::as_const(snapCandidates)) {
            for (const StaleSnapRevision &rev : known) {
                if (rev.filePath == path) {
                    revisions << rev;
                    mBatchSnapSizes.insert(path, rev.size);
                    break;
                }
            }
        }
    }

    // ONE call for the whole run: every root-owned path and every snap
    // revision shares a single elevated invocation (SSO-29426).
    if (!plainPaths.isEmpty() || !revisions.isEmpty()) {
        mCleanerService->cleanBatch(plainPaths, revisions);
        for (const CleanerService::SkippedPath &skip : mCleanerService->lastSkipped())
            mBatchSkippedPaths.insert(skip.path, CleanerService::skipReasonText(skip));
        for (const QString &path : std::as_const(plainPaths))
            mBatchRemovedPaths.insert(path);
    }

    if (!flatpakPaths.isEmpty() && mToolManager) {
        // `flatpak uninstall --unused` runs unprivileged; it removes every
        // unused runtime, as the System Cleaner's "all unused Flatpak
        // runtimes" item does.
        mToolManager->removeUnusedFlatpakRuntimes();
        for (const QString &path : std::as_const(flatpakPaths))
            mBatchFlatpakPaths.insert(path);
    }
}

TrustSafetyActionResult MaintenanceWizardCleanProvider::performItem(const TrustSafetyActionItem &item,
                                                                    bool dryRun)
{
    TrustSafetyActionResult result;
    result.itemId = item.id;

    const QFileInfo fi(item.command);

    if (dryRun) {
        result.succeeded  = fi.exists();
        result.bytesFreed = fi.isDir() ? 0 : fi.size();
        return result;
    }

    // Snap revision removed by the batch's `snap remove`.
    if (mBatchSnapSizes.contains(item.command)) {
        result.succeeded  = true;
        result.bytesFreed = static_cast<qint64>(mBatchSnapSizes.value(item.command));
        return result;
    }

    if (mBatchFlatpakPaths.contains(item.command)) {
        result.succeeded  = true;
        result.bytesFreed = item.estimatedSizeBytes;
        return result;
    }

    if (mBatchRemovedPaths.contains(item.command)) {
        // Directories are emptied rather than unlinked, so only a plain file
        // is expected to be gone; a directory fails only if it was skipped.
        const bool skipped = mBatchSkippedPaths.contains(item.command);
        result.succeeded  = !skipped && (fi.isDir() || !fi.exists());
        result.bytesFreed = result.succeeded ? item.estimatedSizeBytes : 0;
        if (!result.succeeded) {
            result.error = skipped
                ? QObject::tr("Skipped: %1").arg(mBatchSkippedPaths.value(item.command))
                : QObject::tr("Failed to remove: %1").arg(item.command);
        }
        return result;
    }

    // Item the batch did not cover (no CleanerService, or an unmatched snap
    // entry): report it rather than silently elevating a second time.
    result.succeeded = false;
    result.error = QObject::tr("Not removed: %1").arg(item.command);
    return result;
}
