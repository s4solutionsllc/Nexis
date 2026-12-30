// SSO-30422: a window that refuses its close event cancels the whole quit, and
// Qt asks the windows in no fixed order, so each quit is repeated.

#include <QtTest>
#include <QAction>
#include <QCloseEvent>
#include <QDialog>
#include <QStandardPaths>
#include <QtConcurrent>
#include <functional>
#include <memory>

#include "app.h"
#include "nexis_application.h"
#include "mini_monitor_window.h"
#include "setting_manager.h"
#include "tray_menu_model.h"
#include <Utils/command_util.h>

namespace {

class TestApplication : public NexisApplication
{
public:
    using NexisApplication::NexisApplication;
    void forgetQuit()
    {
        mQuitting = false;
        quitAccepted = false;
    }

    bool event(QEvent *event) override
    {
        const bool handled = NexisApplication::event(event);
        if (event->type() == QEvent::Quit)
            quitAccepted = event->isAccepted();
        return handled;
    }

    bool quitAccepted = false;
};

TestApplication *testApp() { return static_cast<TestApplication *>(qApp); }

class RefusingDialog : public QDialog
{
public:
    using QDialog::QDialog;

protected:
    void closeEvent(QCloseEvent *event) override { event->ignore(); }
};

// Runs the trigger inside a real event loop. The watchdog only ends the loop for
// a refused quit; the answer comes from the event, not from how long it took.
bool quits(const std::function<void()> &trigger)
{
    QTimer watchdog;
    watchdog.setSingleShot(true);
    QObject::connect(&watchdog, &QTimer::timeout, qApp, [] { qApp->exit(); });
    watchdog.start(1000);
    testApp()->quitAccepted = false;
    QTimer::singleShot(0, qApp, trigger);
    qApp->exec();
    return testApp()->quitAccepted;
}

struct Windows
{
    std::unique_ptr<App> main;
    MiniMonitorWindow *monitor = nullptr;

    Windows()
    {
        testApp()->forgetQuit();
        SettingManager::ins()->setMiniMonitorVisible(false);
        main = std::make_unique<App>();
        monitor = main->findChild<MiniMonitorWindow *>();
        main->show();
        monitor->show();
        QCoreApplication::processEvents();
    }

    QAction *action(const QString &text) const
    {
        const auto actions = main->findChildren<QAction *>();
        for (QAction *candidate : actions) {
            if (candidate->text() == text)
                return candidate;
        }
        return nullptr;
    }
};

} // namespace

class TestQuitBehavior : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        SettingManager::ins()->setMinimizeToTray(false);
    }

    void quitExitsAndKeepsTheMonitor_data()
    {
        QTest::addColumn<QString>("actionText");
        QTest::addColumn<bool>("mainWindowShowing");

        QTest::newRow("tray Quit, both windows") << "Quit" << true;
        QTest::newRow("tray Quit, monitor only") << "Quit" << false;
        QTest::newRow("File > Quit Nexis") << "Quit Nexis" << true;
    }

    void quitExitsAndKeepsTheMonitor()
    {
        QFETCH(QString, actionText);
        QFETCH(bool, mainWindowShowing);

        for (int run = 0; run < 20; ++run) {
            Windows windows;
            if (!mainWindowShowing)
                windows.main->hide();
            QAction *quit = windows.action(actionText);
            QVERIFY(quit);

            QVERIFY2(quits([quit] { quit->trigger(); }),
                     qPrintable(QStringLiteral("quit refused on run %1").arg(run)));
            QVERIFY2(SettingManager::ins()->getMiniMonitorVisible(),
                     qPrintable(QStringLiteral("monitor saved as closed on run %1").arg(run)));
        }
    }

    void closingTheMainWindowExitsAndKeepsTheMonitor()
    {
        Windows windows;
        QVERIFY(quits([&windows] { windows.main->close(); }));
        QVERIFY(SettingManager::ins()->getMiniMonitorVisible());
    }

    void closingTheMonitorByHandKeepsItClosed()
    {
        Windows windows;

        QVERIFY(!quits([&windows] { windows.monitor->close(); }));
        QVERIFY(!windows.monitor->isVisible());
        QVERIFY(windows.main->isVisible());
        QVERIFY(!SettingManager::ins()->getMiniMonitorVisible());
    }

    void refusingModalDialogCancelsTheQuit()
    {
        Windows windows;
        RefusingDialog dialog(windows.main.get());
        dialog.setModal(true);
        dialog.show();
        QCoreApplication::processEvents();

        QVERIFY(!quits([&windows] { windows.action("Quit")->trigger(); }));
        QVERIFY(!NexisApplication::isQuitting());
        QVERIFY(windows.main->isVisible());
        QVERIFY(windows.monitor->isVisible());
        QVERIFY(SettingManager::ins()->getMiniMonitorVisible());
    }

    void quitDoesNotWaitForABackgroundCheck_data()
    {
        QTest::addColumn<bool>("mainWindowShowing");

        QTest::newRow("main window showing") << true;
        QTest::newRow("main window hidden") << false;
    }

    void quitDoesNotWaitForABackgroundCheck()
    {
        QFETCH(bool, mainWindowShowing);
        Windows windows;
        if (!mainWindowShowing)
            windows.main->hide();

        QSemaphore started;
        QFuture<void> check = QtConcurrent::run([&started, token = CommandUtil::cancelToken()] {
            const CommandUtil::CancellableScope scope(token);
            started.release();
            CommandUtil::execWithStatus("sleep", {"30"});
        });
        started.acquire();

        QElapsedTimer timer;
        timer.start();
        QVERIFY(quits([&windows] { windows.action("Quit")->trigger(); }));
        check.waitForFinished();
        QVERIFY2(timer.elapsed() < 10000, qPrintable(QString::number(timer.elapsed())));
    }

    void closeHidesToTray_data()
    {
        QTest::addColumn<bool>("minimizeToTray");
        QTest::addColumn<bool>("trayAvailable");
        QTest::addColumn<bool>("quitting");
        QTest::addColumn<bool>("hides");

        QTest::newRow("setting on, tray") << true << true << false << true;
        QTest::newRow("setting on, tray, quitting") << true << true << true << false;
        QTest::newRow("setting on, no tray") << true << false << false << false;
        QTest::newRow("setting on, no tray, quitting") << true << false << true << false;
        QTest::newRow("setting off, tray") << false << true << false << false;
        QTest::newRow("setting off, tray, quitting") << false << true << true << false;
        QTest::newRow("setting off, no tray") << false << false << false << false;
        QTest::newRow("setting off, no tray, quitting") << false << false << true << false;
    }

    void closeHidesToTray()
    {
        QFETCH(bool, minimizeToTray);
        QFETCH(bool, trayAvailable);
        QFETCH(bool, quitting);
        QFETCH(bool, hides);

        QCOMPARE(::closeHidesToTray(minimizeToTray, trayAvailable, quitting), hides);
    }
};

int main(int argc, char *argv[])
{
    Q_INIT_RESOURCE(static);
    QStandardPaths::setTestModeEnabled(true);

    TestApplication app(argc, argv);
    app.setApplicationName("nexis-quit-test");
    app.setQuitOnLastWindowClosed(false);

    TestQuitBehavior test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_quit_behavior.moc"
