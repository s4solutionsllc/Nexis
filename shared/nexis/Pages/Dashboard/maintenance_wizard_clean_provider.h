// SSO-15481 / SSO-29426: Trust & Safety provider behind the System Checkup
// ("Clean Safe Items") flow. Lives in its own header/source so tests drive
// the real class rather than a copy.
//
// scan() replays the wizard's already-collected CleanerService::ScanResult as
// TrustSafetyActionItems (no second filesystem scan). beginExecution() removes
// the whole selection through ONE CleanerService::cleanBatch() call — at most
// one elevated invocation, so one admin-password prompt per run — and
// performItem() only reports on what that batch handled.

#ifndef MAINTENANCE_WIZARD_CLEAN_PROVIDER_H
#define MAINTENANCE_WIZARD_CLEAN_PROVIDER_H

#include <Common/trust_safety_types.h>
#include <Managers/cleaner_service.h>
#include <Tools/package_tool_shared.h>

#include <QHash>
#include <QList>
#include <QSet>

class ToolManager;

class MaintenanceWizardCleanProvider : public TrustSafetyActionProvider
{
public:
    // `snapRevisions` maps SNAP_FLATPAK_REVISIONS scan entries (by .snap file
    // path) back to a name + revision. When empty and snap items are
    // selected, they are looked up through `toolManager` at execution time.
    MaintenanceWizardCleanProvider(const CleanerService::ScanResult &scanResult,
                                   const QList<CleanerService::CleanCategory> &safeCategories,
                                   CleanerService *cleanerService,
                                   ToolManager *toolManager = nullptr,
                                   const QList<StaleSnapRevision> &snapRevisions = {});

    void scan(QAtomicInt *cancelled,
              const std::function<void(const TrustSafetyActionItem &)> &itemFound) override;

    void beginExecution(const QList<TrustSafetyActionItem> &items, bool dryRun) override;

    TrustSafetyActionResult performItem(const TrustSafetyActionItem &item, bool dryRun) override;

private:
    CleanerService::ScanResult mScanResult;
    QList<CleanerService::CleanCategory> mSafeCategories;
    CleanerService *mCleanerService;
    ToolManager *mToolManager;
    QList<StaleSnapRevision> mSnapRevisions;

    // Filled by beginExecution(); read by performItem().
    QSet<QString> mBatchRemovedPaths;                 // item.command values handled by cleanBatch()
    QHash<QString, QString> mBatchSkippedPaths;       // path -> reason cleanBatch() left it in place
    QHash<QString, quint64> mBatchSnapSizes;          // snap file path -> revision size
    QSet<QString> mBatchFlatpakPaths;                 // runtime entries handled by the flatpak step
};

#endif // MAINTENANCE_WIZARD_CLEAN_PROVIDER_H
