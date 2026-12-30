#include "tray_health_monitor.h"

#include <Managers/cleaner_service.h>
#include <Utils/menu_bar_format_util.h>
#include <Utils/format_util.h>

#include <QtConcurrent>
#include <QPointer>

TrayHealthMonitor::TrayHealthMonitor(QObject *parent) : QObject(parent)
{
    connect(&mHealthFeed, &HealthScoreFeed::changed, this, [this]() {
        if (mEnabled)
            updateScoreText();
    });
}

TrayHealthMonitor::~TrayHealthMonitor()
{
    setEnabled(false);

    // Backstop: block destruction until a detached clean worker that may
    // still hold a QPointer to *this* has finished.
    mCleanFuture.waitForFinished();
}

void TrayHealthMonitor::setEnabled(bool enabled)
{
    if (mEnabled == enabled)
        return;
    mEnabled = enabled;
    mLastScoreText.clear(); // re-enabling must emit even an unchanged score
    mHealthFeed.setEnabled(enabled);
    if (mEnabled)
        updateScoreText();
}

void TrayHealthMonitor::updateScoreText()
{
    // SSO-23854: same composite/label + format string as the Dashboard tile
    // (MenuBarFormatUtil::formatHealthTitle). SSO-29038: and the same inputs —
    // temp/battery/SMART are fed too when present.
    const HealthScoreCalculator &calc = mHealthFeed.calculator();
    const int score = calc.compositeScore();
    const QString label = calc.scoreLabel();
    const QString text = MenuBarFormatUtil::formatHealthTitle(score, label);
    if (text == mLastScoreText)
        return;
    mLastScoreText = text;
    emit scoreTextChanged(text);
}

void TrayHealthMonitor::startClean()
{
    // SSO-23854: same CleanerService::safeCategories() set and QtConcurrent +
    // QPointer + invokeMethod pattern as MaintenanceWizardDialog::runChecks().
    if (mCleaning)
        return;
    mCleaning = true;
    emit cleanStateChanged(tr("Cleaning…"), false);

    QPointer<TrayHealthMonitor> self(this);
    mCleanFuture = QtConcurrent::run([self]() {
        CleanerService::CleanResult result =
            CleanerService::ins()->clean(CleanerService::safeCategories());
        if (!self) return;
        QMetaObject::invokeMethod(self.data(), [self, result]() {
            if (!self) return;
            self->onCleanFinished(result.totalBytesFreed, result.totalFilesRemoved);
        }, Qt::QueuedConnection);
    });
}

void TrayHealthMonitor::onCleanFinished(quint64 bytesFreed, int filesRemoved)
{
    mCleaning = false;
    emit cleanStateChanged(tr("Clean Now"), true);

    // design.md: dialogs stay to one sentence, never a silent no-op.
    const QString message = (bytesFreed > 0)
        ? tr("Freed %1 across %n item(s).", "", filesRemoved).arg(FormatUtil::formatBytes(bytesFreed))
        : tr("Nothing to clean — your system is already tidy.");

    emit cleanCompleted(message);
}
