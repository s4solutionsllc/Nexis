#include <QtTest>
#include <QStandardPaths>

#include "mini_monitor_window.h"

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
