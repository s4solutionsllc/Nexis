#include <QTest>
#include "health_score_inputs.h"
#include <Info/memory_info.h>
#include <Info/disk_info.h>
#include <Info/disk_health_info.h>

class TestHealthScoreInputs : public QObject
{
    Q_OBJECT

private slots:
    void cpuScore_noLoad();
    void cpuScore_zeroCoreCount();
    void cpuScore_halfLoad();
    void cpuScore_fullyLoaded();
    void cpuScore_overloaded();

    void memoryScore_zeroTotal();
    void memoryScore_empty();
    void memoryScore_half();
    void memoryScore_full();

    void diskScore_empty();
    void diskScore_skipsZeroSizeDisks();
    void diskScore_capacityWeighted();

    void tempScore_coolIsFull();
    void tempScore_ramp();
    void tempScore_atOrAboveLimit();

    void batteryScore_clamps();

    void smartScore_noDrives();
    void smartScore_failedWins();
    void smartScore_worstDriveWins();
    void smartScore_unknownPercentIgnored();
    void smartScore_unreadableDriveSkipped();
};

void TestHealthScoreInputs::cpuScore_noLoad()
{
    QCOMPARE(HealthScoreInputs::cpuScore(4, 0.0), 100);
}

void TestHealthScoreInputs::cpuScore_zeroCoreCount()
{
    QCOMPARE(HealthScoreInputs::cpuScore(0, 2.0), 100);
}

void TestHealthScoreInputs::cpuScore_halfLoad()
{
    QCOMPARE(HealthScoreInputs::cpuScore(4, 2.0), 50);
}

void TestHealthScoreInputs::cpuScore_fullyLoaded()
{
    QCOMPARE(HealthScoreInputs::cpuScore(4, 4.0), 0);
}

void TestHealthScoreInputs::cpuScore_overloaded()
{
    // load1m/coreCount > 1 clamps to 0, never negative.
    QCOMPARE(HealthScoreInputs::cpuScore(4, 8.0), 0);
}

void TestHealthScoreInputs::memoryScore_zeroTotal()
{
    MemorySnapshot snap;
    snap.total = 0;
    snap.used = 0;
    QCOMPARE(HealthScoreInputs::memoryScore(snap), 100);
}

void TestHealthScoreInputs::memoryScore_empty()
{
    MemorySnapshot snap;
    snap.total = 1000;
    snap.used = 0;
    QCOMPARE(HealthScoreInputs::memoryScore(snap), 100);
}

void TestHealthScoreInputs::memoryScore_half()
{
    MemorySnapshot snap;
    snap.total = 1000;
    snap.used = 500;
    QCOMPARE(HealthScoreInputs::memoryScore(snap), 50);
}

void TestHealthScoreInputs::memoryScore_full()
{
    MemorySnapshot snap;
    snap.total = 1000;
    snap.used = 1000;
    QCOMPARE(HealthScoreInputs::memoryScore(snap), 0);
}

void TestHealthScoreInputs::diskScore_empty()
{
    QCOMPARE(HealthScoreInputs::diskScore(QList<Disk>()), 100);
}

void TestHealthScoreInputs::diskScore_skipsZeroSizeDisks()
{
    Disk zero;
    zero.size = 0;
    zero.used = 0;
    Disk half;
    half.size = 1000;
    half.used = 500;
    QCOMPARE(HealthScoreInputs::diskScore({zero, half}), 50);
}

void TestHealthScoreInputs::diskScore_capacityWeighted()
{
    // A full 1000-byte disk and an empty 3000-byte disk: (0*1000 + 100*3000)/4000 = 75.
    Disk full;
    full.size = 1000;
    full.used = 1000;
    Disk empty;
    empty.size = 3000;
    empty.used = 0;
    QCOMPARE(HealthScoreInputs::diskScore({full, empty}), 75);
}

void TestHealthScoreInputs::tempScore_coolIsFull()
{
    QCOMPARE(HealthScoreInputs::tempScore(45.0), 100);
    QCOMPARE(HealthScoreInputs::tempScore(60.0), 100);
}

void TestHealthScoreInputs::tempScore_ramp()
{
    // 60C -> 100, 100C -> 0, linear between: 80C -> 50.
    QCOMPARE(HealthScoreInputs::tempScore(80.0), 50);
}

void TestHealthScoreInputs::tempScore_atOrAboveLimit()
{
    QCOMPARE(HealthScoreInputs::tempScore(100.0), 0);
    QCOMPARE(HealthScoreInputs::tempScore(120.0), 0);
}

void TestHealthScoreInputs::batteryScore_clamps()
{
    QCOMPARE(HealthScoreInputs::batteryScore(87), 87);
    QCOMPARE(HealthScoreInputs::batteryScore(130), 100);
    QCOMPARE(HealthScoreInputs::batteryScore(-1), 0);
}

void TestHealthScoreInputs::smartScore_noDrives()
{
    QCOMPARE(HealthScoreInputs::smartScore(QList<DriveHealth>()), 100);
}

void TestHealthScoreInputs::smartScore_failedWins()
{
    DriveHealth ok;
    ok.healthPercent = 90;
    DriveHealth bad;
    bad.smartPassed = false;
    bad.healthPercent = 95;
    QCOMPARE(HealthScoreInputs::smartScore({ok, bad}), 0);
}

void TestHealthScoreInputs::smartScore_worstDriveWins()
{
    DriveHealth a;
    a.healthPercent = 90;
    DriveHealth b;
    b.healthPercent = 70;
    DriveHealth weak;
    weak.healthPercent = 30;   // < 50 reports as 50
    QCOMPARE(HealthScoreInputs::smartScore({a, b}), 70);
    QCOMPARE(HealthScoreInputs::smartScore({a, weak}), 50);
}

void TestHealthScoreInputs::smartScore_unknownPercentIgnored()
{
    DriveHealth unknown;   // healthPercent -1, smartPassed true
    QCOMPARE(HealthScoreInputs::smartScore({unknown}), 100);
}

void TestHealthScoreInputs::smartScore_unreadableDriveSkipped()
{
    // SSO-29040: a drive with no readable SMART data must not drag or lift the score.
    DriveHealth unreadable;   // no data at all
    DriveHealth weak;
    weak.healthPercent = 70;
    QCOMPARE(HealthScoreInputs::smartScore({unreadable, weak}), 70);
}

QTEST_MAIN(TestHealthScoreInputs)
#include "test_health_score_inputs.moc"
