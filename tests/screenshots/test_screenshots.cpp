#include <QTest>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFontDatabase>
#include <QImage>
#include <QPainter>
#include <QRegion>
#include <QSet>
#include <QStackedWidget>
#include <QScreen>
#include <QStyleFactory>
#include <QStandardPaths>
#include <QStringList>
#include <QRegularExpression>
#include <QPushButton>
#include <QTabWidget>

#include "app.h"
#include "Managers/app_manager.h"
#include "Managers/setting_manager.h"
#include "Managers/tool_manager.h"
#include "Managers/data_refresh_service.h"
#include "signal_mapper.h"
#include "Pages/SystemCleaner/system_cleaner_page.h"
#include "Pages/SystemLogs/system_logs_page.h"

// Per-channel fuzz: pixels whose R/G/B/A all differ by ≤ this value count as
// equal. Tolerates anti-aliasing + minor font-rendering drift without letting
// real colour regressions slip through.
static constexpr int kChannelFuzz = 8;

// Default whole-page tolerance, measured against *unmasked* pixels. Dynamic
// regions (charts, process tables, live counters) are masked away first, so
// the remaining surface is the stable chrome — we expect near-pixel-perfect
// matches there.
static constexpr double kDefaultTolerance = 1.0;

static constexpr QSize kCaptureSize(1024, 768);

struct CompareResult {
    bool passed = false;
    double diffPercent = 0.0;
    int diffPixels = 0;
    int comparedPixels = 0;   // total - masked
    int maskedPixels = 0;
    QImage diffImage;
    QString sizeError;        // set instead of a pixel diff when sizes differ
};

struct PageInfo {
    QString className;
    QString screenshotName;
    // Child widget classes (matched via QObject::inherits) whose on-screen
    // rectangles are masked out before comparison.
    QStringList dynamicClassNames;
    // Child widget objectNames whose rectangles are masked out.
    QStringList dynamicObjectNames;
};

// Per-page declaration of which child widgets render live data and should be
// masked. Anything not listed here is expected to be byte-stable (modulo
// per-channel fuzz) between the reference capture and the comparison run.
static const QVector<PageInfo> kPageMap = {
    // SSO-15971: DashboardPage::buildSystemSummary() renames this widget from
    // "systemSummary" (its .ui name) to "systemSummaryCard" for the
    // #systemSummaryCard QSS selector, before any capture — mask by the
    // post-rename name or this silently stops masking the hostname/OS/CPU/RAM
    // card, which is genuinely different on every CI runner.
    //
    // SSO-17802: Dashboard is the most text-dense page (full nav sidebar +
    // section headers), so it's also the most sensitive to font
    // hinting/anti-aliasing drift. A binary built with a Qt distribution
    // other than the canonical one baked into
    // .github/workflows/screenshot-baselines.yml (apt qt6-base-dev on
    // ubuntu:26.04 for Linux, brew qt@6 for macOS) — e.g. a conda toolchain,
    // or Qt's offscreen QPA without the reference environment's fonts — will
    // show a spurious whole-sidebar text diff here even though the app
    // hasn't changed. Confirmed by diffing the committed PNGs against a
    // fresh canonical capture (byte-identical) while a local conda +
    // offscreen-QPA build reported ~2.3% unmasked pixel diff on both themes.
    // Re-run via the "Regenerate Screenshot Baselines" workflow before
    // trusting a local Dashboard-only failure as a real regression.
    {"DashboardPage",     "dashboard",
        {"DashboardTileWrapper", "MetricTileBase", "NetworkTile"},
        {"systemSummaryCard", "lblFooterRight"}},
    {"HardwareInfoPage",  "hardware_info",     {}, {}},
    {"StartupAppsPage",   "startup_apps",      {"QAbstractItemView"}, {}},
    // SSO-15956: showEvent() kicks off an async background disk-size scan on
    // first display, so whether it has finished by capture time is a race —
    // captureAndCompare() waits it out explicitly (see the SystemCleanerPage
    // special-case below) before grabbing the pixmap. lblCatSize still needs
    // masking because the *computed* byte totals are real filesystem data
    // (empty on a fresh CI container, but non-empty and environment-specific
    // on a contributor's machine), same rationale as DashboardPage's
    // systemSummary mask above.
    {"SystemCleanerPage", "system_cleaner",    {}, {"lblCatSize"}},
    {"SearchPage",        "search",            {}, {}},
    {"ServicesPage",      "services",          {"QAbstractItemView"}, {}},
    {"ProcessesPage",     "processes",         {"QAbstractItemView"}, {}},
    {"UninstallerPage",   "uninstaller",       {"QAbstractItemView"}, {}},
    // SSO-3737 / FW-09: DiskUsageLauncherWidget now hosts a second
    // entry-point button for the built-in treemap, and its labelling
    // already depends on which disk-usage tool the host has installed —
    // mask it the same way HistoryChart is masked.
    // SSO-26719: OomKillsWidget's status line and (if toggled on)
    // CpuCoreDetailWidget's per-core list both render live, host-dependent
    // values folded into the CPU/Memory cards — mask them too.
    {"ResourcesPage",     "resources",
        {"HistoryChart", "DiskUsageLauncherWidget", "OomKillsWidget", "CpuCoreDetailWidget"}, {}},
    // SSO-26720: same page, History mode. Resource history recording is off
    // by default (SettingManager::getResourceHistoryEnabled() == false in a
    // fresh test environment), so this always renders the deterministic
    // disabled-state prompt rather than any live/host-specific chart data —
    // no dynamic masking needed. See the "resources_history" special-case
    // below for the mode switch.
    {"ResourcesPage",     "resources_history", {}, {}},
    {"HelpersPage",       "helpers",           {}, {}},
    {"NetworkUsagePage",  "network_usage",     {"BarChartWidget"}, {}},
    {"SettingsPage",      "settings",          {}, {}},
    {"DiskToolsPage",     "disk_tools",        {"QAbstractItemView"}, {}},
    // SSO-24963: the page renders its "No scan loaded." empty state until the
    // user presses Scan, so the map area itself is deterministic. The folder
    // combo is not — it is prefilled with QDir::homePath(), which differs on
    // every runner — so it is masked by objectName.
    {"DiskMapPage",       "disk_map",          {}, {"diskMapFolderCombo"}},
    {"BootAnalysisPage",  "boot_analysis",     {"QAbstractItemView"}, {"metricTileValue"}},
    {"ShredderPage",      "shredder",          {}, {}},
    {"SystemLogsPage",    "system_logs",       {"QAbstractItemView"}, {}},
// SSO-13745 / SSO-14981: Linux-only pages deferred from round-1 capture.
// All three require their runtime check to pass (APT tool, docker CLI,
// gsettings + org.gnome.desktop.interface schema) for the page widget to
// exist in mSlidingStacked; the capture CI installs the needed packages.
// SSO-15601: on hosts where a check fails (e.g. docker-less build
// containers) the page is never registered — pageRuntimeAvailable() below
// skips the entry instead of hard-failing, mirroring App's registration.
#ifdef Q_OS_LINUX
    {"APTSourceManagerPage", "apt_source_manager", {"QAbstractItemView"}, {}},
    {"DockerPage",            "docker",             {"QAbstractItemView"}, {}},
    {"GnomeSettingsPage",     "gnome_settings",     {}, {}},
#endif
};

class ScreenshotTests : public QObject
{
    Q_OBJECT

private:
    App *mApp = nullptr;
    QStackedWidget *mStacked = nullptr;
    QString mPlatform;
    QString mRefDir;
    QString mOutDir;
    QString mFailDir;
    double mTolerance = kDefaultTolerance;
    int mChannelFuzz = kChannelFuzz;
    bool mGenerateMode = false;

    static QString platformDir()
    {
#ifdef Q_OS_MACOS
        return QStringLiteral("macos");
#else
        return QStringLiteral("linux");
#endif
    }

    // SSO-15601: App registers some pages only when the host passes a
    // runtime tool check (see app.cpp). Mirror those exact checks here so
    // a host without the optional tool skips the entry cleanly, while a
    // host that passes the check but is missing the widget still fails —
    // that combination is a real registration bug.
    static bool pageRuntimeAvailable(const QString &className)
    {
        if (className == QLatin1String("APTSourceManagerPage") ||
            className == QLatin1String("HomebrewPage"))
            return ToolManager::ins()->checkSourceRepository();
        if (className == QLatin1String("DockerPage"))
            return ToolManager::ins()->checkDocker();
        if (className == QLatin1String("GnomeSettingsPage"))
            return ToolManager::ins()->checkGnomeSettings();
        return true;
    }

    // Build a mask region (in `root` coordinates) covering every child of
    // `page` that matches one of the declared dynamic class/object names.
    //
    // SSO-15971: a `dynamicObjectNames` entry that matches zero widgets
    // (e.g. the widget was renamed or removed) degrades silently to "mask
    // nothing there" instead of an error — that's exactly how the Dashboard
    // systemSummary mask went stale through two baseline refreshes without
    // anyone noticing. `unmatchedObjectNames`, when provided, is filled with
    // any `dynamicObjectNames` entry that matched no child widget so the
    // caller can fail loudly. Class-based masks are intentionally excluded:
    // they can legitimately match zero widgets on conditionally-registered
    // pages (SSO-15601).
    static QRegion buildMaskRegion(QWidget *page, QWidget *root, const PageInfo &info,
                                   QStringList *unmatchedObjectNames = nullptr)
    {
        QRegion mask;
        if (!page || !root) return mask;

        const QList<QWidget *> allChildren = page->findChildren<QWidget *>();
        const QSet<QString> nameFilter(info.dynamicObjectNames.begin(),
                                       info.dynamicObjectNames.end());
        QSet<QString> matchedNames;

        auto addWidgetRect = [&](QWidget *w) {
            if (!w || !w->isVisible()) return;
            const QSize size = w->size();
            if (size.isEmpty()) return;
            const QPoint topLeft = w->mapTo(root, QPoint(0, 0));
            mask = mask.united(QRect(topLeft, size));
        };

        for (QWidget *w : allChildren) {
            if (!nameFilter.isEmpty() && nameFilter.contains(w->objectName())) {
                matchedNames.insert(w->objectName());
                addWidgetRect(w);
                continue;
            }
            for (const QString &cls : info.dynamicClassNames) {
                if (w->inherits(cls.toLatin1().constData())) {
                    addWidgetRect(w);
                    break;
                }
            }
        }

        if (unmatchedObjectNames) {
            for (const QString &name : info.dynamicObjectNames) {
                if (!matchedNames.contains(name))
                    unmatchedObjectNames->append(name);
            }
        }
        return mask;
    }

    static QImage maskBufferFor(const QRegion &mask, int w, int h)
    {
        QImage buf(w, h, QImage::Format_Grayscale8);
        buf.fill(0);
        if (mask.isEmpty()) return buf;
        QPainter p(&buf);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        for (const QRect &r : mask) p.drawRect(r);
        p.end();
        return buf;
    }

    static CompareResult compareImages(const QImage &actual,
                                       const QImage &reference,
                                       const QRegion &mask,
                                       double tolerancePercent,
                                       int channelFuzz)
    {
        CompareResult result;

        if (actual.size() != reference.size()) {
            result.sizeError = QString("size mismatch: captured %1x%2, reference %3x%4")
                .arg(actual.width()).arg(actual.height())
                .arg(reference.width()).arg(reference.height());
            return result;
        }

        const QImage a = actual.convertToFormat(QImage::Format_ARGB32);
        const QImage b = reference.convertToFormat(QImage::Format_ARGB32);

        const int w = a.width();
        const int h = a.height();
        const QImage maskBuf = maskBufferFor(mask, w, h);

        result.diffImage = QImage(w, h, QImage::Format_ARGB32);
        result.diffImage.fill(Qt::transparent);

        // Faint blue overlay for the masked region so failure artifacts make
        // it obvious which pixels were ignored.
        if (!mask.isEmpty()) {
            QPainter overlay(&result.diffImage);
            overlay.setPen(Qt::NoPen);
            overlay.setBrush(QColor(0, 128, 255, 40));
            for (const QRect &r : mask) overlay.drawRect(r);
        }

        QPainter diffPainter(&result.diffImage);
        diffPainter.setPen(QColor(255, 0, 0, 220));

        for (int y = 0; y < h; ++y) {
            const QRgb *ar = reinterpret_cast<const QRgb *>(a.constScanLine(y));
            const QRgb *br = reinterpret_cast<const QRgb *>(b.constScanLine(y));
            const uchar *mr = maskBuf.constScanLine(y);
            for (int x = 0; x < w; ++x) {
                if (mr[x]) {
                    ++result.maskedPixels;
                    continue;
                }
                ++result.comparedPixels;
                const QRgb ap = ar[x];
                const QRgb bp = br[x];
                const int dr = qAbs(qRed(ap)   - qRed(bp));
                const int dg = qAbs(qGreen(ap) - qGreen(bp));
                const int db = qAbs(qBlue(ap)  - qBlue(bp));
                const int da = qAbs(qAlpha(ap) - qAlpha(bp));
                if (dr > channelFuzz || dg > channelFuzz ||
                    db > channelFuzz || da > channelFuzz) {
                    ++result.diffPixels;
                    diffPainter.drawPoint(x, y);
                }
            }
        }

        diffPainter.end();

        result.diffPercent = (result.comparedPixels > 0)
            ? (static_cast<double>(result.diffPixels) / result.comparedPixels * 100.0)
            : 0.0;
        result.passed = result.diffPercent <= tolerancePercent;
        return result;
    }

    QWidget *findPageByClassName(const QString &className) const
    {
        if (!mStacked) return nullptr;
        for (int i = 0; i < mStacked->count(); ++i) {
            QWidget *w = mStacked->widget(i);
            if (w && QString::fromLatin1(w->metaObject()->className()) == className)
                return w;
        }
        return nullptr;
    }

    void captureHelpersTabsForReview(QWidget *helpersPage, const QString &reviewDir)
    {
        QDir().mkpath(reviewDir);
        QPushButton *first = nullptr;
        // ONLY the tab row. Panels contain their own checkable buttons that
        // act on the system (Power Profile sets the CPU governor), so a
        // page-wide search for checkable buttons must never be clicked through.
        QWidget *tabRow = helpersPage->findChild<QWidget *>(QStringLiteral("toolsContainer"));
        QVERIFY2(tabRow, "HelpersPage tab row (#toolsContainer) not found");
        // Direct children only: the Linux Power Profile switcher sits in this
        // row as a nested widget, and its buttons change the CPU governor.
        const QList<QPushButton *> buttons =
            tabRow->findChildren<QPushButton *>(QString(), Qt::FindDirectChildrenOnly);
        for (QPushButton *button : buttons) {
            if (!button->isCheckable() || !button->isVisible())
                continue;
            if (!first)
                first = button;
            button->click();
            QApplication::processEvents();
            QTest::qWait(400);
            // Tabs built in code have no objectName; name the file after the label.
            QString name = button->text().toLower();
            name.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("_"));
            mApp->grab().toImage().save(reviewDir + "/helpers_" + name + ".png");
        }
        if (first) {
            first->click();
            QApplication::processEvents();
            QTest::qWait(100);
        }
    }

    // Non-default tabs of pages whose tab switch only changes a stacked
    // widget. Uncompared, like the Helpers captures above.
    void captureGnomeTabsForReview(QWidget *gnomePage, const QString &reviewDir)
    {
        QDir().mkpath(reviewDir);
        for (const char *name : {"btnWindowManager", "btnMouse", "btnDesktop"}) {
            auto *button = gnomePage->findChild<QPushButton *>(QLatin1String(name));
            if (!button || button->isHidden())
                continue;
            button->click();
            QApplication::processEvents();
            QTest::qWait(400);
            mApp->grab().toImage().save(reviewDir + "/gnome_settings_" + QString::fromLatin1(name).mid(3).toLower() + ".png");
        }
        if (auto *first = gnomePage->findChild<QPushButton *>(QStringLiteral("btnAppearance"))) {
            first->click();
            QApplication::processEvents();
            QTest::qWait(100);
        }
    }

    void captureDockerTabsForReview(QWidget *dockerPage, const QString &reviewDir)
    {
        auto *tabs = dockerPage->findChild<QTabWidget *>(QStringLiteral("tabWidget"));
        QVERIFY2(tabs, "DockerPage #tabWidget not found");
        QDir().mkpath(reviewDir);
        for (int i = 1; i < tabs->count(); ++i) {
            tabs->setCurrentIndex(i);
            QApplication::processEvents();
            QTest::qWait(400);
            mApp->grab().toImage().save(reviewDir + "/docker_" + tabs->tabText(i).toLower() + ".png");
        }
        tabs->setCurrentIndex(0);
        QApplication::processEvents();
        QTest::qWait(100);
    }

    void captureAndCompare(const QString &theme)
    {
        SettingManager::ins()->setColorScheme(theme == "dark" ? "dark" : "light");
        AppManager::ins()->updateStylesheet();
        QApplication::processEvents();
        QTest::qWait(300);

        const QString themeOutDir = mOutDir + "/" + theme;
        QDir().mkpath(themeOutDir);

        const QString themeRefDir = mRefDir + "/" + theme;
        const QString themeFailDir = mFailDir + "/" + theme;
        QStringList mismatches;

        // Explicit-gap handling: if the platform/theme has no committed
        // baseline PNGs at all, skip with a loud message instead of QFAILing
        // every page. Once baselines are generated and committed, missing
        // *individual* PNGs become a hard failure below.
        if (!mGenerateMode) {
            QDir refQDir(themeRefDir);
            const QStringList existing = refQDir.exists()
                ? refQDir.entryList({"*.png"}, QDir::Files)
                : QStringList();
            if (existing.isEmpty()) {
                QSKIP(qPrintable(QString("No reference baselines for %1/%2 — "
                                         "regenerate via scripts/update_screenshots.sh "
                                         "or the Regenerate Screenshot Baselines workflow")
                                 .arg(mPlatform, theme)));
            }
        }

        for (const auto &page : kPageMap) {
            if (!pageRuntimeAvailable(page.className)) {
                qInfo() << "Skipping" << page.className << "(" << theme << ")"
                        << "— host runtime tool check failed, page not "
                           "registered in App (SSO-15601)";
                continue;
            }

            QWidget *widget = findPageByClassName(page.className);
            QVERIFY2(widget, qPrintable(QString("Page widget '%1' not found in stacked widget "
                                                "— check kPageMap and App::ensureAllPages()")
                                        .arg(page.className)));

            mStacked->setCurrentWidget(widget);
            QApplication::processEvents();
            QTest::qWait(100);

            // SSO-15956: SystemCleanerPage::showEvent() fires an async
            // background disk-size scan on first display (mHasScanned ==
            // false). Whether it finishes inside the 100ms wait above is a
            // real race — depending on the outcome, the scan/schedule
            // buttons are enabled or disabled, the progress bar is shown or
            // hidden, and it may reflow the layout beneath it. Block here
            // until the worker settles so every run captures the same
            // (post-scan) chrome instead of flipping between the two.
            if (auto *cleanerPage = qobject_cast<SystemCleanerPage *>(widget)) {
                QElapsedTimer scanTimer;
                scanTimer.start();
                while (cleanerPage->isScanInProgress() && scanTimer.elapsed() < 15000) {
                    QApplication::processEvents();
                    QTest::qWait(50);
                }
                QVERIFY2(!cleanerPage->isScanInProgress(),
                    "SystemCleanerPage background scan did not settle within 15s "
                    "— capture would race it (SSO-15956)");

                // SSO-26742: isScanInProgress() drops as soon as
                // onScanFinished() runs, but that same slot's setText() and
                // widget hide() calls only post a layout request — they land
                // on the next event-loop pass, not this one. Settle that
                // posted layout before grab() or the capture can catch the
                // card grid and size labels mid-reflow.
                QApplication::processEvents();
                QTest::qWait(200);
            }

            // SSO-24820: SystemLogsPage auto-fetches up to 500 real entries
            // from the host's log service on display. On macOS that returns
            // genuine live system/network log lines; a screenshot baseline
            // committed to git forever must never bake in real host data.
            // Force it back to a deterministic empty state before capture.
            if (auto *logsPage = qobject_cast<SystemLogsPage *>(widget)) {
                logsPage->resetForScreenshotTest();
            }

            // SSO-26720: ResourcesPage now covers two screenshotName entries
            // ("resources" for Live, "resources_history" for History) backed
            // by the same widget — click the matching mode button before
            // capture. Both entries explicitly (re-)select their mode rather
            // than trusting the page's current state, since the two share
            // one widget across both dark/light captureAndCompare() runs.
            if (page.className == QLatin1String("ResourcesPage")) {
                const QString buttonName = page.screenshotName == QLatin1String("resources_history")
                    ? QStringLiteral("resourcesHistoryModeButton")
                    : QStringLiteral("resourcesLiveModeButton");
                auto *modeButton = widget->findChild<QToolButton *>(buttonName);
                QVERIFY2(modeButton, qPrintable(QString("ResourcesPage: '%1' not found — "
                                                         "Live/History switch renamed?").arg(buttonName)));
                if (!modeButton->isChecked()) {
                    QTest::mouseClick(modeButton, Qt::LeftButton);
                    for (int i = 0; i < 10; ++i) {
                        QApplication::processEvents();
                        QTest::qWait(100);
                    }
                }
            }

            QPixmap pixmap = mApp->grab();
            QImage captured = pixmap.toImage();

            const QString outPath = themeOutDir + "/" + page.screenshotName + ".png";
            captured.save(outPath);

            // Helpers hosts a dozen tool panels behind its tab row, several of
            // them platform-specific (CPU tuning, swappiness, battery threshold
            // on Linux; Tweaks, snapshots, cache rebuild on macOS). They show
            // live system data, so they are not compared; instead every tab is
            // written to <out>/review/ so a human can check each panel in both
            // themes on each platform.
            if (page.className == QLatin1String("HelpersPage"))
                captureHelpersTabsForReview(widget, themeOutDir + "/review");
            else if (page.className == QLatin1String("GnomeSettingsPage"))
                captureGnomeTabsForReview(widget, themeOutDir + "/review");
            else if (page.className == QLatin1String("DockerPage"))
                captureDockerTabsForReview(widget, themeOutDir + "/review");

            if (mGenerateMode) {
                QVERIFY2(captured.size() == kCaptureSize,
                    qPrintable(QString("%1 (%2): refusing to write a baseline captured at "
                                       "%3x%4, expected %5x%6")
                               .arg(page.screenshotName, theme)
                               .arg(captured.width()).arg(captured.height())
                               .arg(kCaptureSize.width()).arg(kCaptureSize.height())));
                const QString refPath = themeRefDir + "/" + page.screenshotName + ".png";
                QDir().mkpath(themeRefDir);
                captured.save(refPath);
                qInfo() << "Generated:" << refPath;
                continue;
            }

            const QString refPath = themeRefDir + "/" + page.screenshotName + ".png";
            if (!QFile::exists(refPath)) {
                mismatches << QString("Reference missing: %1 — the baseline set is out of sync "
                                      "with kPageMap. Regenerate with scripts/update_screenshots.sh.")
                              .arg(refPath);
                continue;
            }

            QImage reference(refPath);
            QStringList unmatchedMaskNames;
            QRegion mask = buildMaskRegion(widget, mApp, page, &unmatchedMaskNames);
            QVERIFY2(unmatchedMaskNames.isEmpty(),
                qPrintable(QString("%1 (%2): dynamicObjectNames mask entries matched no child "
                                   "widget: %3 — stale mask name (widget renamed/removed?) "
                                   "silently stops masking that region instead of failing "
                                   "loudly (SSO-15971)")
                           .arg(page.className, theme, unmatchedMaskNames.join(", "))));

            CompareResult cmp = compareImages(captured, reference, mask,
                                              mTolerance, mChannelFuzz);

            if (!cmp.sizeError.isEmpty()) {
                QDir().mkpath(themeFailDir);
                captured.save(themeFailDir + "/" + page.screenshotName + "_actual.png");
                reference.save(themeFailDir + "/" + page.screenshotName + "_reference.png");
                qWarning() << "MISMATCH:" << page.screenshotName
                           << "(" << theme << ")" << cmp.sizeError;
                mismatches << QString("%1 (%2): %3").arg(page.screenshotName, theme, cmp.sizeError);
                continue;
            }

            if (!cmp.passed) {
                QDir().mkpath(themeFailDir);

                const QString baseName = page.screenshotName;
                captured.save(themeFailDir + "/" + baseName + "_actual.png");
                reference.save(themeFailDir + "/" + baseName + "_reference.png");
                cmp.diffImage.save(themeFailDir + "/" + baseName + "_diff.png");

                qWarning() << "MISMATCH:" << page.screenshotName
                           << "(" << theme << ")"
                           << cmp.diffPercent << "% of unmasked pixels differ"
                           << "(" << cmp.diffPixels << "/" << cmp.comparedPixels << ");"
                           << cmp.maskedPixels << "pixels masked";
            }

            // Record and keep going: stopping at the first mismatch hid every
            // later page, so one stale baseline meant nothing else was checked.
            if (!cmp.passed) {
                mismatches << QString("%1 (%2): %3% of unmasked pixels differ (%4/%5; %6 masked) — see %7")
                    .arg(page.screenshotName, theme)
                    .arg(cmp.diffPercent, 0, 'f', 3)
                    .arg(cmp.diffPixels)
                    .arg(cmp.comparedPixels)
                    .arg(cmp.maskedPixels)
                    .arg(themeFailDir + "/" + page.screenshotName + "_diff.png");
            }
        }

        QVERIFY2(mismatches.isEmpty(), qPrintable(mismatches.join("\n")));
    }

private slots:
    void initTestCase()
    {
        mPlatform = platformDir();

        QString srcDir = QString::fromLatin1(PROJECT_SOURCE_DIR);
        mRefDir = srcDir + "/tests/reference_screenshots/" + mPlatform;

        mOutDir = QDir::currentPath() + "/test_screenshots/" + mPlatform;
        QDir().mkpath(mOutDir);

        mFailDir = QDir::currentPath() + "/test_screenshots/failures/" + mPlatform;

        QByteArray tolEnv = qgetenv("NEXIS_SCREENSHOT_TOLERANCE");
        if (!tolEnv.isEmpty()) {
            bool ok;
            double val = tolEnv.toDouble(&ok);
            if (ok && val >= 0.0)
                mTolerance = val;
        }

        QByteArray fuzzEnv = qgetenv("NEXIS_SCREENSHOT_CHANNEL_FUZZ");
        if (!fuzzEnv.isEmpty()) {
            bool ok;
            int val = fuzzEnv.toInt(&ok);
            if (ok && val >= 0)
                mChannelFuzz = val;
        }

        mGenerateMode = qEnvironmentVariableIsSet("NEXIS_GENERATE_REFS");

        qApp->setApplicationName("nexis");
        qApp->setApplicationDisplayName("Nexis");
        qApp->setWindowIcon(QIcon(":/static/logo.svg"));
        qApp->setDesktopFileName("nexis");

#ifdef Q_OS_MAC
        QStringList paths = QIcon::themeSearchPaths();
        paths << "/opt/homebrew/share/icons" << "/usr/local/share/icons";
        QIcon::setThemeSearchPaths(paths);
#endif
        if (QIcon::themeName().isEmpty())
            QIcon::setThemeName("Adwaita");
        QIcon::setFallbackThemeName("Adwaita");

        QFontDatabase::addApplicationFont(":/static/font/Ubuntu-R.ttf");

        mApp = new App();
#ifdef Q_OS_MACOS
        // AppKit shrinks an on-screen window to fit the runner's usable screen.
        mApp->setAttribute(Qt::WA_DontShowOnScreen);
#endif
        mApp->resize(kCaptureSize);
        mApp->show();
        QApplication::processEvents();
        QTest::qWait(500);

        // FR-97: pages are constructed lazily on first navigation. The
        // screenshot suite needs every page present in the stacked widget,
        // so force-construct here.
        mApp->ensureAllPages();
        QApplication::processEvents();
        QTest::qWait(200);

        mStacked = mApp->findChild<QStackedWidget *>();
        QVERIFY2(mStacked, "Could not find QStackedWidget in App");

        qInfo() << "Platform:" << mPlatform;
        qInfo() << "Reference dir:" << mRefDir;
        qInfo() << "Output dir:" << mOutDir;
        qInfo() << "Tolerance:" << mTolerance << "% of unmasked pixels";
        qInfo() << "Per-channel fuzz:" << mChannelFuzz;
        qInfo() << "Generate mode:" << mGenerateMode;
        qInfo() << "Pages in stacked widget:" << mStacked->count();
    }

    void cleanupTestCase()
    {
        DataRefreshService::ins()->stop();
        if (mApp) {
            mApp->hide();
            mApp = nullptr;
        }
        QString testConfig = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
        QDir(testConfig).removeRecursively();
    }

    // ── Self-tests for the comparison harness ────────────────────────────
    // These validate that compareImages() behaves correctly under the
    // mask + fuzz contract, so a green ScreenshotTests run on a clean
    // baseline can't also be hiding a broken comparison routine.

    void selfTest_identicalImagesPass()
    {
        QImage img(64, 48, QImage::Format_ARGB32);
        img.fill(QColor(40, 80, 160));
        CompareResult r = compareImages(img, img, QRegion(), 0.0, 0);
        QVERIFY(r.passed);
        QCOMPARE(r.diffPixels, 0);
    }

    void selfTest_perChannelFuzzAccepted()
    {
        QImage a(32, 32, QImage::Format_ARGB32);
        QImage b(32, 32, QImage::Format_ARGB32);
        a.fill(QColor(100, 100, 100, 255));
        // All channels differ by +5 — within ≤ 8 fuzz, must count as equal.
        b.fill(QColor(105, 105, 105, 255));
        CompareResult r = compareImages(a, b, QRegion(), 0.0, kChannelFuzz);
        QVERIFY2(r.passed,
            qPrintable(QString("expected fuzz pass; diff=%1%, pixels=%2/%3")
                .arg(r.diffPercent).arg(r.diffPixels).arg(r.comparedPixels)));
        QCOMPARE(r.diffPixels, 0);
    }

    void selfTest_perChannelFuzzExceededFails()
    {
        QImage a(32, 32, QImage::Format_ARGB32);
        QImage b(32, 32, QImage::Format_ARGB32);
        a.fill(QColor(100, 100, 100, 255));
        // Delta of 10 per channel exceeds fuzz=8 — every pixel must register
        // as different.
        b.fill(QColor(110, 110, 110, 255));
        CompareResult r = compareImages(a, b, QRegion(), 0.0, kChannelFuzz);
        QVERIFY(!r.passed);
        QCOMPARE(r.diffPixels, 32 * 32);
    }

    void selfTest_unmaskedDifferenceDetected()
    {
        QImage ref(100, 100, QImage::Format_ARGB32);
        ref.fill(QColor(0, 0, 0, 255));
        QImage actual = ref.copy();
        // Paint a clearly-different 20×20 block at (60, 60) — outside any
        // mask. The comparator must flag this as a regression.
        QPainter p(&actual);
        p.fillRect(60, 60, 20, 20, QColor(255, 0, 0, 255));
        p.end();

        // 400 differing pixels out of 10000 = 4% > 1% tolerance → fails.
        CompareResult r = compareImages(actual, ref, QRegion(), 1.0, kChannelFuzz);
        QVERIFY2(!r.passed,
            qPrintable(QString("expected detection; diff=%1%, diffPixels=%2")
                .arg(r.diffPercent).arg(r.diffPixels)));
        QCOMPARE(r.diffPixels, 400);
        QVERIFY(r.diffPercent > 1.0);
    }

    void selfTest_maskedDifferenceIgnored()
    {
        QImage ref(100, 100, QImage::Format_ARGB32);
        ref.fill(QColor(0, 0, 0, 255));
        QImage actual = ref.copy();
        // Same alteration, but this time inside the masked rectangle —
        // comparator must ignore it.
        QPainter p(&actual);
        p.fillRect(60, 60, 20, 20, QColor(255, 0, 0, 255));
        p.end();

        QRegion mask(QRect(55, 55, 30, 30));
        CompareResult r = compareImages(actual, ref, mask, 1.0, kChannelFuzz);
        QVERIFY2(r.passed,
            qPrintable(QString("mask should hide alteration; diff=%1%, diffPixels=%2, masked=%3")
                .arg(r.diffPercent).arg(r.diffPixels).arg(r.maskedPixels)));
        QCOMPARE(r.diffPixels, 0);
        QVERIFY(r.maskedPixels >= 20 * 20);
    }

    void selfTest_maskDoesNotHideAdjacentRegression()
    {
        // Mask covers (55..85, 55..85). Paint a regression at (10, 10) just
        // outside the mask — must still fire.
        QImage ref(100, 100, QImage::Format_ARGB32);
        ref.fill(QColor(0, 0, 0, 255));
        QImage actual = ref.copy();
        QPainter p(&actual);
        p.fillRect(10, 10, 20, 20, QColor(255, 0, 0, 255));
        p.end();

        QRegion mask(QRect(55, 55, 30, 30));
        CompareResult r = compareImages(actual, ref, mask, 1.0, kChannelFuzz);
        QVERIFY(!r.passed);
        QCOMPARE(r.diffPixels, 400);
    }

    void selfTest_sizeMismatchFails()
    {
        QImage a(64, 64, QImage::Format_ARGB32);
        QImage b(100, 100, QImage::Format_ARGB32);
        a.fill(Qt::black);
        b.fill(Qt::black);
        CompareResult r = compareImages(a, b, QRegion(), 99.0, 64);
        QVERIFY(!r.passed);
        QCOMPARE(r.sizeError,
                 QStringLiteral("size mismatch: captured 64x64, reference 100x100"));
    }

    // ── Actual screenshot comparison slots ───────────────────────────────

    void screenshotDarkTheme()
    {
        captureAndCompare("dark");
    }

    void screenshotLightTheme()
    {
        captureAndCompare("light");
    }
};

int main(int argc, char *argv[])
{
    Q_INIT_RESOURCE(static);
    QApplication app(argc, argv);
    app.setStyle(QStyleFactory::create("Fusion"));
    QStandardPaths::setTestModeEnabled(true);
    ScreenshotTests tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "test_screenshots.moc"
