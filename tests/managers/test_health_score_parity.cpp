#include <QTest>

#include "health_score_calculator.h"
#include <Info/battery_info.h>
#include <Info/disk_health_info.h>
#include <Info/disk_info.h>
#include <Info/memory_info.h>

// SSO-29038: Tray, Mini Monitor, Dashboard tile and System Checkup each feed a
// HealthScoreCalculator from their own signal wiring, but all go through the
// apply*() methods. These tests replay one system snapshot in each surface's
// update order (including repeated ticks) and require the same number + label.
namespace {

struct Snapshot {
    int coreCount = 8;
    double load1m = 4.0;            // cpu 50
    MemorySnapshot mem;             // memory 25
    QList<Disk> disks;              // disk 50
    double tempC = 80.0;            // temp 50
    BatteryData battery;            // battery 80
    QList<DriveHealth> drives;      // smart 70

    Snapshot()
    {
        mem.total = 1000;
        mem.used = 750;
        Disk d;
        d.size = 1000;
        d.used = 890;                // 89% used -> curve score 50 (SSO-29039)
        disks = {d};
        battery.hasBattery = true;
        battery.healthPercent = 80;
        DriveHealth dh;
        dh.healthPercent = 70;
        drives = {dh};
    }
};

// Tray / Mini Monitor / Dashboard: component-at-a-time live updates.
void feedLive(HealthScoreCalculator &c, const Snapshot &s, bool repeatTicks)
{
    c.setComponentAvailable("temp", true);
    c.setComponentAvailable("battery", true);
    c.setComponentAvailable("smart", true);
    const int rounds = repeatTicks ? 3 : 1;
    for (int i = 0; i < rounds; ++i) {
        c.applyDisks(s.disks);
        c.applyMemory(s.mem);
        c.applyCpu(s.coreCount, s.load1m);
        c.applyTemp(s.tempC);
        c.applyBattery(s.battery);
        c.applyDrives(s.drives);
    }
}

// System Checkup: one-shot snapshot.
void feedOneShot(HealthScoreCalculator &c, const Snapshot &s)
{
    c.applyCpu(s.coreCount, s.load1m);
    c.applyMemory(s.mem);
    c.applyDisks(s.disks);
    c.setComponentAvailable("temp", true);
    c.setComponentAvailable("battery", true);
    c.applyTemp(s.tempC);
    c.applyBattery(s.battery);
    c.applyDrives(s.drives);
}

} // namespace

class TestHealthScoreParity : public QObject
{
    Q_OBJECT

private slots:
    void allSurfacesAgree();
    void expectedCompositeValue();
    void memoryIsScoredNotDefaulted();
    void smartUnavailableWithoutDrives();
    void batteryWithUnknownHealthIsExcluded();
    void labelBands();
};

void TestHealthScoreParity::allSurfacesAgree()
{
    const Snapshot s;
    HealthScoreCalculator tray, dashboard, checkup;
    feedLive(tray, s, false);
    feedLive(dashboard, s, true);
    feedOneShot(checkup, s);

    QCOMPARE(dashboard.compositeScore(), tray.compositeScore());
    QCOMPARE(checkup.compositeScore(), tray.compositeScore());
    QCOMPARE(checkup.scoreLabel(), tray.scoreLabel());
    QCOMPARE(dashboard.components().size(), 6);
    QCOMPARE(checkup.components().size(), 6);
}

void TestHealthScoreParity::expectedCompositeValue()
{
    // cpu 50*.15 + mem 25*.20 + disk 50*.25 + temp 50*.15 + bat 80*.10 + smart 70*.15
    // = 7.5 + 5 + 12.5 + 7.5 + 8 + 10.5 = 51
    HealthScoreCalculator c;
    feedOneShot(c, Snapshot());
    QCOMPARE(c.compositeScore(), 51);
}

void TestHealthScoreParity::memoryIsScoredNotDefaulted()
{
    // Regression: System Checkup never fed memory, leaving it at 100.
    Snapshot s;
    HealthScoreCalculator withMem, withoutMem;
    feedOneShot(withMem, s);
    s.mem.used = 0;   // a genuinely idle machine
    feedOneShot(withoutMem, s);
    QVERIFY(withMem.compositeScore() < withoutMem.compositeScore());
}

void TestHealthScoreParity::smartUnavailableWithoutDrives()
{
    HealthScoreCalculator c;
    c.applyDrives(QList<DriveHealth>());
    for (const HealthComponent &comp : c.components())
        QVERIFY(comp.id != QLatin1String("smart"));
    // SSO-29040: an unreadable (Unknown) drive doesn't make SMART available.
    c.applyDrives({DriveHealth()});
    for (const HealthComponent &comp : c.components())
        QVERIFY(comp.id != QLatin1String("smart"));
    DriveHealth dh;
    dh.healthPercent = 60;
    c.applyDrives({dh});
    bool found = false;
    for (const HealthComponent &comp : c.components())
        found = found || comp.id == QLatin1String("smart");
    QVERIFY(found);
}

void TestHealthScoreParity::batteryWithUnknownHealthIsExcluded()
{
    // GH#648: a power_supply "battery" with no capacity data reports -1.
    Snapshot s;
    s.battery.healthPercent = -1;
    HealthScoreCalculator live, checkup;
    feedLive(live, s, true);
    feedOneShot(checkup, s);
    for (const HealthScoreCalculator *c : {&live, &checkup}) {
        QCOMPARE(c->components().size(), 5);
        for (const HealthComponent &comp : c->components())
            QVERIFY(comp.id != QLatin1String("battery"));
    }
    QCOMPARE(live.compositeScore(), checkup.compositeScore());
}

void TestHealthScoreParity::labelBands()
{
    // Three bands (header documents them): >=75 Excellent, >=40 Good, else Poor.
    auto labelFor = [](int score) {
        HealthScoreCalculator c;
        c.setCpuScore(score);
        c.setMemoryScore(score);
        c.setDiskScore(score);
        return c.scoreLabel();
    };
    QCOMPARE(labelFor(100), QStringLiteral("Excellent"));
    QCOMPARE(labelFor(75), QStringLiteral("Excellent"));
    QCOMPARE(labelFor(74), QStringLiteral("Good"));
    QCOMPARE(labelFor(40), QStringLiteral("Good"));
    QCOMPARE(labelFor(39), QStringLiteral("Poor"));
    QCOMPARE(labelFor(0), QStringLiteral("Poor"));
}

QTEST_MAIN(TestHealthScoreParity)
#include "test_health_score_parity.moc"
