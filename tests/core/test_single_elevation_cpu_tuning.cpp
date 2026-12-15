// SSO-29427: Tools -> CPU Tuning -> Apply (and the launch restore) must ask for
// the admin password once. Every sudoExecWithStatus call is one pkexec prompt,
// so the test counts calls through CommandUtil::setSudoInterceptor against the
// real CpuTuning code; nothing is elevated and no sysfs file is written.

#include <QTest>

#include "Info/cpu_tuning.h"
#include "Utils/command_util.h"

namespace {
struct Seen { QString cmd; QStringList args; };
}

class TestSingleElevationCpuTuning : public QObject
{
    Q_OBJECT

    QList<Seen> mCalls;

    void install(int exitCode = 0)
    {
        mCalls.clear();
        CommandUtil::setSudoInterceptor([this, exitCode](const QString &cmd, const QStringList &args,
                                                          const QByteArray &, ExecResult &out) {
            mCalls.append({cmd, args});
            out.exitCode = exitCode;
            return true;
        });
    }

private slots:
    void cleanup() { CommandUtil::setSudoInterceptor({}); }

    void applyEverything_isOneElevatedCall();
    void minIsWrittenBeforeMax();
    void restore_freqOnly_isOneCall();
    void nothingToWrite_neverElevates();
    void invalidGovernor_neverElevates();
    void invalidFreqRange_neverElevates();
    void failureIsReported();
};

void TestSingleElevationCpuTuning::applyEverything_isOneElevatedCall()
{
    install();
    CpuTuning::ApplyRequest req;
    req.wholeGovernor = "powersave";
    req.perCoreGovernors = {qMakePair(0, QStringLiteral("performance")),
                            qMakePair(2, QStringLiteral("schedutil"))};
    req.setFreqRange = true;
    req.minKHz = 800000;
    req.maxKHz = 3200000;
    req.setTurbo = false;

    QVERIFY(CpuTuning::applyAll(req));
    QCOMPARE(mCalls.size(), 1);
    QCOMPARE(mCalls.first().cmd, QStringLiteral("sh"));
    const QString script = mCalls.first().args.value(1);
    QVERIFY(script.contains("powersave"));
    QVERIFY(script.contains("cpu0/cpufreq/scaling_governor"));
    QVERIFY(script.contains("cpu2/cpufreq/scaling_governor"));
    QVERIFY(script.contains("scaling_min_freq"));
    QVERIFY(script.contains("scaling_max_freq"));

    // Turbo joins the same script when this host has a turbo knob; otherwise
    // refusing (no elevation at all) is the old behaviour. Never two calls.
    install();
    req.setTurbo = true;
    req.turboOn = false;
    CpuTuning::applyAll(req);
    QVERIFY(mCalls.size() <= 1);
}

void TestSingleElevationCpuTuning::minIsWrittenBeforeMax()
{
    CpuTuning::ApplyRequest req;
    req.setFreqRange = true;
    req.minKHz = 800000;
    req.maxKHz = 3200000;
    QString script;
    QVERIFY(CpuTuning::buildApplyScript(req, &script));
    const int minAt = script.indexOf("scaling_min_freq");
    const int maxAt = script.indexOf("scaling_max_freq");
    QVERIFY(minAt >= 0 && maxAt > minAt);
}

void TestSingleElevationCpuTuning::restore_freqOnly_isOneCall()
{
    install();
    CpuTuning::ApplyRequest req;
    req.setFreqRange = true;
    req.minKHz = 800000;
    req.maxKHz = 2400000;
    QVERIFY(CpuTuning::applyAll(req));
    QCOMPARE(mCalls.size(), 1);
}

void TestSingleElevationCpuTuning::nothingToWrite_neverElevates()
{
    install();
    QVERIFY(CpuTuning::applyAll(CpuTuning::ApplyRequest{}));
    QCOMPARE(mCalls.size(), 0);
}

void TestSingleElevationCpuTuning::invalidGovernor_neverElevates()
{
    install();
    for (const QString &bad : {QStringLiteral("perf; reboot"), QStringLiteral("a b"),
                               QStringLiteral("x$(id)"), QStringLiteral("gov1")}) {
        CpuTuning::ApplyRequest req;
        req.wholeGovernor = bad;
        QVERIFY2(!CpuTuning::applyAll(req), qPrintable(bad));

        CpuTuning::ApplyRequest core;
        core.perCoreGovernors = {qMakePair(0, bad)};
        QVERIFY2(!CpuTuning::applyAll(core), qPrintable(bad));
    }
    QCOMPARE(mCalls.size(), 0);
}

void TestSingleElevationCpuTuning::invalidFreqRange_neverElevates()
{
    install();
    CpuTuning::ApplyRequest req;
    req.setFreqRange = true;
    req.minKHz = 3000000; req.maxKHz = 1000000;   // min > max
    QVERIFY(!CpuTuning::applyAll(req));
    req.minKHz = 0; req.maxKHz = 1000000;
    QVERIFY(!CpuTuning::applyAll(req));
    QCOMPARE(mCalls.size(), 0);
}

void TestSingleElevationCpuTuning::failureIsReported()
{
    install(/*exitCode=*/126);
    CpuTuning::ApplyRequest req;
    req.wholeGovernor = "powersave";
    QVERIFY(!CpuTuning::applyAll(req));
    QCOMPARE(mCalls.size(), 1);
}

QTEST_MAIN(TestSingleElevationCpuTuning)
#include "test_single_elevation_cpu_tuning.moc"
