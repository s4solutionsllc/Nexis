#include <QTest>
#include <limits>
#include "Info/sensor_policy.h"

namespace {
ThermalSensor mk(const QString &chip, const QString &rawLabel, double crit = -1.0, double max = -1.0)
{
    ThermalSensor s;
    s.id = chip + "/" + rawLabel;
    s.deviceName = chip;
    s.rawLabel = rawLabel;
    s.label = rawLabel;
    s.critTemp = crit;
    s.maxTemp = max;
    return s;
}

SensorStats seen(std::initializer_list<double> values)
{
    SensorStats st;
    qint64 t = 0;
    for (double v : values) { st.observe(v, t); t += 1000; }
    return st;
}
}  // namespace

class TestSensorPolicy : public QObject
{
    Q_OBJECT

private slots:
    // Junk heuristics (Coruscant's nct6798 + PCH inputs)
    void junk_floatingAuxtinInputs();
    void junk_pchInputsReadingZero();
    void junk_pecicalibrationValue();
    void junk_realSensorsAreNotFlagged();
    void junk_superIoNeverChangesOnlyAfterEnoughSamples();
    void junk_aboveOwnCritOnSuperIoOnly();
    void junk_erraticJumps();
    void junk_verdictIsStickyForTheSession();

    // Evaluation / user prefs
    void eval_junkExcludedByDefaultAndUserCanReinclude();
    void eval_hiddenNeverFeedsCalculations();
    void eval_userExcludeOnRealSensor();

    // Summary (thermal summary, health score and alerts all read this)
    void summary_ignoresExcludedAndKeepsIndices();
    void summary_coruscantMaxIsRealHardware();
    void summary_allExcludedIsInvalid();

    // Prefs persistence
    void prefs_jsonRoundTrip();
    void prefs_defaultsAreNotStored();
    void prefs_malformedJsonIsHarmless();
    void prefs_validateRejectsBadShapes();
};

void TestSensorPolicy::junk_floatingAuxtinInputs()
{
    // AUXTIN0 = 98, AUXTIN3 = 84, AUXTIN2 = -61 on the nct6798.
    for (double v : {98.0, 84.0, -61.0}) {
        const auto verdict = SensorPolicy::classify(mk("nct6798", "AUXTIN0"), seen({v, v}));
        QVERIFY2(verdict.junk, qPrintable(QString::number(v)));
        QVERIFY(!verdict.reason.isEmpty());
    }
}

void TestSensorPolicy::junk_pchInputsReadingZero()
{
    for (const char *l : {"PCH_CHIP_TEMP", "PCH_CPU_TEMP", "PCH_MCH_TEMP", "PCH_CHIP_CPU_MAX_TEMP"})
        QVERIFY(SensorPolicy::classify(mk("nct6798", l), seen({0.0, 0.0, 0.0})).junk);
}

void TestSensorPolicy::junk_pecicalibrationValue()
{
    // Flagged from the label alone: no reading needed, and 52 C looks plausible.
    QVERIFY(SensorPolicy::classify(mk("nct6798", "PECI Agent 0 Calibration"), SensorStats()).junk);
    QVERIFY(SensorPolicy::classify(mk("nct6798", "PECI Agent 0 Calibration"), seen({52.0})).junk);
}

void TestSensorPolicy::junk_realSensorsAreNotFlagged()
{
    QVERIFY(!SensorPolicy::classify(mk("k10temp", "Tctl"), seen({55.0, 56.0})).junk);
    QVERIFY(!SensorPolicy::classify(mk("nvme", "Composite", 84.8), seen({41.0})).junk);
    QVERIFY(!SensorPolicy::classify(mk("jc42", ""), seen({38.5})).junk);
    QVERIFY(!SensorPolicy::classify(mk("nct6798", "SYSTIN"), seen({32.0, 32.0})).junk);
    QVERIFY(!SensorPolicy::classify(mk("nct6798", "CPUTIN"), seen({44.0})).junk);
    // A connected AUXTIN thermistor in a believable range stays included.
    QVERIFY(!SensorPolicy::classify(mk("nct6798", "AUXTIN1"), seen({35.0, 36.0})).junk);
    // Nothing observed yet and no static signal: not flagged.
    QVERIFY(!SensorPolicy::classify(mk("k10temp", "Tctl"), SensorStats()).junk);
}

void TestSensorPolicy::junk_superIoNeverChangesOnlyAfterEnoughSamples()
{
    SensorStats st;
    for (int i = 0; i < 29; ++i) st.observe(40.0, i * 1000);
    QVERIFY(!SensorPolicy::classify(mk("nct6798", "SYSTIN"), st).junk);
    st.observe(40.0, 29000);
    QVERIFY(SensorPolicy::classify(mk("nct6798", "SYSTIN"), st).junk);
    // A steady real sensor on a non-Super-I/O chip is fine (jc42 resolves 0.0625 C).
    QVERIFY(!SensorPolicy::classify(mk("jc42", ""), st).junk);
}

void TestSensorPolicy::junk_aboveOwnCritOnSuperIoOnly()
{
    QVERIFY(SensorPolicy::classify(mk("nct6798", "AUXTIN1", 100.0), seen({35.0, 105.0, 36.0})).junk);
    // Never auto-exclude a real chip that is genuinely overheating.
    QVERIFY(!SensorPolicy::classify(mk("k10temp", "Tctl", 95.0), seen({96.0, 97.0})).junk);
}

void TestSensorPolicy::junk_erraticJumps()
{
    SensorStats st;
    st.observe(30.0, 0);
    st.observe(95.0, 1000);
    st.observe(30.0, 2000);
    QVERIFY(!SensorPolicy::classify(mk("acpitz", ""), st).junk);   // 2 jumps
    st.observe(95.0, 3000);
    QVERIFY(SensorPolicy::classify(mk("acpitz", ""), st).junk);    // 3 jumps
    // The same swing spread over minutes is a workload change, not erratic.
    SensorStats slow;
    for (int i = 0; i < 6; ++i) slow.observe(i % 2 ? 95.0 : 30.0, i * 60000);
    QVERIFY(!SensorPolicy::classify(mk("acpitz", ""), slow).junk);
}

void TestSensorPolicy::junk_verdictIsStickyForTheSession()
{
    SensorStats st = seen({98.0});
    QVERIFY(SensorPolicy::classify(mk("nct6798", "AUXTIN0"), st).junk);
    st.observe(45.0, 5000);   // floating inputs wander; the verdict must not flicker
    QVERIFY(SensorPolicy::classify(mk("nct6798", "AUXTIN0"), st).junk);
}

void TestSensorPolicy::eval_junkExcludedByDefaultAndUserCanReinclude()
{
    const ThermalSensor s = mk("nct6798", "AUXTIN0");
    const SensorStats st = seen({98.0});
    SensorEvaluation e = SensorPolicy::evaluate(s, st, SensorPref());
    QVERIFY(e.junk.junk);
    QVERIFY(!e.included);   // excluded from calculations by default...
    QVERIFY(!e.hidden);     // ...but still listed

    SensorPref p;
    p.calc = SensorPref::Calc::Include;
    e = SensorPolicy::evaluate(s, st, p);
    QVERIFY(e.included);
}

void TestSensorPolicy::eval_hiddenNeverFeedsCalculations()
{
    const ThermalSensor s = mk("k10temp", "Tctl");
    SensorPref p;
    p.hidden = true;
    QVERIFY(!SensorPolicy::evaluate(s, seen({60.0}), p).included);
    // Even an explicit "include" cannot override hidden.
    p.calc = SensorPref::Calc::Include;
    const SensorEvaluation e = SensorPolicy::evaluate(s, seen({60.0}), p);
    QVERIFY(e.hidden);
    QVERIFY(!e.included);
}

void TestSensorPolicy::eval_userExcludeOnRealSensor()
{
    SensorPref p;
    p.calc = SensorPref::Calc::Exclude;
    const SensorEvaluation e = SensorPolicy::evaluate(mk("k10temp", "Tctl"), seen({60.0}), p);
    QVERIFY(!e.junk.junk);
    QVERIFY(!e.included);
}

void TestSensorPolicy::summary_ignoresExcludedAndKeepsIndices()
{
    SensorEvaluation in, out;
    out.included = false;
    // readings: [hot-but-excluded, 50, 60]
    const ThermalSummary s = SensorPolicy::summarize({98.0, 50.0, 60.0}, {out, in, in});
    QCOMPARE(s.count, 2);
    QCOMPARE(s.max, 60.0);
    QCOMPARE(s.maxIndex, 2);
    QCOMPARE(s.average, 55.0);
}

void TestSensorPolicy::summary_coruscantMaxIsRealHardware()
{
    struct Row { ThermalSensor s; double v; };
    const QList<Row> rows = {
        {mk("k10temp", "Tctl"), 58.0},
        {mk("k10temp", "Tccd1"), 52.0},
        {mk("nvme", "Composite", 84.8), 41.0},
        {mk("nct6798", "SYSTIN"), 31.0},
        {mk("nct6798", "CPUTIN"), 47.0},
        {mk("nct6798", "AUXTIN0"), 98.0},
        {mk("nct6798", "AUXTIN3"), 84.0},
        {mk("nct6798", "AUXTIN2"), -61.0},
        {mk("nct6798", "PCH_CHIP_TEMP"), 0.0},
        {mk("nct6798", "PCH_CPU_TEMP"), 0.0},
        {mk("nct6798", "PECI Agent 0 Calibration"), 52.0},
    };
    QList<double> readings;
    QList<SensorEvaluation> evals;
    int junk = 0;
    for (const Row &r : rows) {
        readings << r.v;
        evals << SensorPolicy::evaluate(r.s, seen({r.v, r.v}), SensorPref());
        if (evals.last().junk.junk) ++junk;
    }
    QCOMPARE(junk, 6);   // AUXTIN0/2/3, two PCH inputs, PECI calibration

    // Without the policy the floating 98 C input is the "max" (the bug)...
    QCOMPARE(ThermalInfo::summarize(readings).max, 98.0);
    // ...with it the max is the CPU Tctl.
    const ThermalSummary s = SensorPolicy::summarize(readings, evals);
    QCOMPARE(s.max, 58.0);
    QCOMPARE(s.maxIndex, 0);
    QCOMPARE(s.count, 5);
}

void TestSensorPolicy::summary_allExcludedIsInvalid()
{
    SensorEvaluation out;
    out.included = false;
    QVERIFY(!SensorPolicy::summarize({50.0, 60.0}, {out, out}).isValid());
    // A short eval list never lets extra readings leak into the summary.
    QVERIFY(!SensorPolicy::summarize({50.0, 60.0}, {}).isValid());
}

void TestSensorPolicy::prefs_jsonRoundTrip()
{
    SensorPrefs p;
    SensorPref a; a.label = "CPU package"; a.calc = SensorPref::Calc::Include;
    SensorPref b; b.hidden = true;
    SensorPref c; c.calc = SensorPref::Calc::Exclude; c.label = QString::fromUtf8("Caf\xC3\xA9 \"quoted\"");
    p.set("k10temp@0000:00:18.3/temp1", a);
    p.set("nct6798@nct6775.656/temp9", b);
    p.set("nvme@0000:01:00.0/temp1", c);

    const SensorPrefs q = SensorPrefs::fromJson(p.toJson());
    QCOMPARE(q.size(), 3);
    QCOMPARE(q.get("k10temp@0000:00:18.3/temp1").label, QStringLiteral("CPU package"));
    QVERIFY(q.get("k10temp@0000:00:18.3/temp1").calc == SensorPref::Calc::Include);
    QVERIFY(q.get("nct6798@nct6775.656/temp9").hidden);
    QCOMPARE(q.get("nvme@0000:01:00.0/temp1").label, c.label);
    QVERIFY(q.get("nvme@0000:01:00.0/temp1").calc == SensorPref::Calc::Exclude);
    QVERIFY(q.get("missing").isDefault());
}

void TestSensorPolicy::prefs_defaultsAreNotStored()
{
    SensorPrefs p;
    SensorPref x; x.hidden = true;
    p.set("a", x);
    QCOMPARE(p.size(), 1);
    p.set("a", SensorPref());   // back to defaults removes the entry
    QVERIFY(p.isEmpty());
    QCOMPARE(p.toJson(), QStringLiteral("{}"));
}

void TestSensorPolicy::prefs_malformedJsonIsHarmless()
{
    QVERIFY(SensorPrefs::fromJson("").isEmpty());
    QVERIFY(SensorPrefs::fromJson("not json").isEmpty());
    QVERIFY(SensorPrefs::fromJson("[1,2,3]").isEmpty());
    // One good entry survives a bad neighbour.
    const SensorPrefs p = SensorPrefs::fromJson(R"({"bad":{"hidden":"yes"},"good":{"hidden":true}})");
    QCOMPARE(p.size(), 1);
    QVERIFY(p.get("good").hidden);
}

void TestSensorPolicy::prefs_validateRejectsBadShapes()
{
    QString why;
    QVERIFY(SensorPrefs::validateJson(R"({"a":{"label":"x","hidden":true,"calc":"exclude"}})", &why));
    QVERIFY(!SensorPrefs::validateJson("[]", &why));
    QVERIFY(!SensorPrefs::validateJson(R"({"a":5})", &why));
    QVERIFY(!SensorPrefs::validateJson(R"({"a":{"calc":"maybe"}})", &why));
    QVERIFY(!SensorPrefs::validateJson(R"({"a":{"hidden":1}})", &why));
    QVERIFY(!SensorPrefs::validateJson(QString(R"({"a":{"label":")") + QString(101, 'x') + "\"}}", &why));
    QVERIFY(!why.isEmpty());
}

QTEST_MAIN(TestSensorPolicy)
#include "test_sensor_policy.moc"
