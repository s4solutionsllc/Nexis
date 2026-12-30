#include <QtTest>
#include <QStandardPaths>

#include "mini_monitor_window.h"

#ifdef Q_OS_MAC
// Bit per title-bar button on screen: 1 close, 2 minimize, 4 zoom.
int shownTitleBarButtons(void *nsView);
#endif

class TestMiniMonitorWindow : public QObject
{
    Q_OBJECT

private slots:
    void titleBarAsksForCloseOnly()
    {
        MiniMonitorWindow window;
        const Qt::WindowFlags flags = window.windowFlags();

        QCOMPARE(window.windowType(), Qt::Window);
        QVERIFY(flags.testFlag(Qt::CustomizeWindowHint));
        QVERIFY(flags.testFlag(Qt::WindowTitleHint));
        QVERIFY(flags.testFlag(Qt::WindowCloseButtonHint));
        QVERIFY(flags.testFlag(Qt::WindowStaysOnTopHint));
        QVERIFY(!flags.testFlag(Qt::WindowMinimizeButtonHint));
        QVERIFY(!flags.testFlag(Qt::WindowMaximizeButtonHint));
        QVERIFY(!flags.testFlag(Qt::FramelessWindowHint));
    }

#ifdef Q_OS_MAC
    void macTitleBarShowsCloseOnly()
    {
        if (QGuiApplication::platformName() != QLatin1String("cocoa"))
            QSKIP("needs a native macOS window");
        MiniMonitorWindow window;

        for (int open = 0; open < 2; ++open) {
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            QCOMPARE(shownTitleBarButtons(reinterpret_cast<void *>(window.winId())), 1);
            window.close();
        }
    }
#endif
};

int main(int argc, char *argv[])
{
    Q_INIT_RESOURCE(static);
    QStandardPaths::setTestModeEnabled(true);

    QApplication app(argc, argv);
    app.setApplicationName("nexis-mini-monitor-test");

    TestMiniMonitorWindow test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_mini_monitor_window.moc"
