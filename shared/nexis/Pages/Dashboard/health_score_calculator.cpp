#include "health_score_calculator.h"

#include <Info/battery_info.h>
#include <Info/disk_health_info.h>
#include <Info/disk_info.h>
#include <Info/memory_info.h>
#include <Utils/health_score_inputs.h>

#include <QCoreApplication>
#include <QtGlobal>

HealthScoreCalculator::HealthScoreCalculator()
{
    mComponents = {
        {"cpu",     "CPU", 100, 0.15, true},
        {"memory",  "MEM", 100, 0.20, true},
        {"disk",    "DSK", 100, 0.25, true},
        {"temp",    "TMP", 100, 0.15, false},
        {"battery", "BAT", 100, 0.10, false},
        {"smart",   "HDD", 100, 0.15, false}
    };
}

void HealthScoreCalculator::setCpuScore(int score)
{
    int idx = indexOfComponent("cpu");
    if (idx >= 0)
        mComponents[idx].score = qBound(0, score, 100);
}

void HealthScoreCalculator::setMemoryScore(int score)
{
    int idx = indexOfComponent("memory");
    if (idx >= 0)
        mComponents[idx].score = qBound(0, score, 100);
}

void HealthScoreCalculator::setDiskScore(int score)
{
    int idx = indexOfComponent("disk");
    if (idx >= 0)
        mComponents[idx].score = qBound(0, score, 100);
}

void HealthScoreCalculator::setTempScore(int score)
{
    int idx = indexOfComponent("temp");
    if (idx >= 0)
        mComponents[idx].score = qBound(0, score, 100);
}

void HealthScoreCalculator::setBatteryScore(int score)
{
    int idx = indexOfComponent("battery");
    if (idx >= 0)
        mComponents[idx].score = qBound(0, score, 100);
}

void HealthScoreCalculator::setSmartScore(int score)
{
    int idx = indexOfComponent("smart");
    if (idx >= 0)
        mComponents[idx].score = qBound(0, score, 100);
}

void HealthScoreCalculator::setComponentAvailable(const QString &id, bool available)
{
    int idx = indexOfComponent(id);
    if (idx >= 0)
        mComponents[idx].available = available;
}

void HealthScoreCalculator::applyCpu(int coreCount, double load1MinAvg)
{
    setCpuScore(HealthScoreInputs::cpuScore(coreCount, load1MinAvg));
}

void HealthScoreCalculator::applyMemory(const MemorySnapshot &snap)
{
    setMemoryScore(HealthScoreInputs::memoryScore(snap));
}

void HealthScoreCalculator::applyDisks(const QList<Disk> &disks)
{
    setDiskScore(HealthScoreInputs::diskScore(disks));
}

void HealthScoreCalculator::applyTemp(double tempC)
{
    setTempScore(HealthScoreInputs::tempScore(tempC));
}

void HealthScoreCalculator::applyBattery(const BatteryData &bat)
{
    // GH#648: health is -1 when unreadable; an unknown battery doesn't contribute.
    setComponentAvailable("battery", bat.healthPercent >= 0);
    setBatteryScore(HealthScoreInputs::batteryScore(bat.healthPercent));
}

void HealthScoreCalculator::applyDrives(const QList<DriveHealth> &drives)
{
    // SSO-29040: the SMART component is available only when at least one drive
    // returned real SMART data; unreadable (Unknown) drives don't count.
    bool anySmartData = false;
    for (const DriveHealth &d : drives) {
        if (d.hasSmartData()) { anySmartData = true; break; }
    }
    setComponentAvailable("smart", anySmartData);
    setSmartScore(HealthScoreInputs::smartScore(drives));
}

int HealthScoreCalculator::compositeScore() const
{
    double totalWeight = 0.0;
    double weightedSum = 0.0;

    for (const auto &c : mComponents) {
        if (!c.available)
            continue;
        totalWeight += c.weight;
        weightedSum += c.weight * c.score;
    }

    if (totalWeight <= 0.0)
        return 100;

    return qBound(0, static_cast<int>(qRound(weightedSum / totalWeight)), 100);
}

QString HealthScoreCalculator::scoreLabel() const
{
    int score = compositeScore();
    if (score >= 75) return QCoreApplication::translate("HealthScoreCalculator", "Excellent");
    if (score >= 40) return QCoreApplication::translate("HealthScoreCalculator", "Good");
    return QCoreApplication::translate("HealthScoreCalculator", "Poor");
}

QList<HealthComponent> HealthScoreCalculator::components() const
{
    QList<HealthComponent> result;
    for (const auto &c : mComponents) {
        if (c.available)
            result.append(c);
    }
    return result;
}

int HealthScoreCalculator::indexOfComponent(const QString &id) const
{
    for (int i = 0; i < mComponents.size(); ++i) {
        if (mComponents[i].id == id)
            return i;
    }
    return -1;
}
