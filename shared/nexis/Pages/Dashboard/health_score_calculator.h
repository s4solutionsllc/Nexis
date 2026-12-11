#ifndef HEALTH_SCORE_CALCULATOR_H
#define HEALTH_SCORE_CALCULATOR_H

#include <QList>
#include <QString>

struct MemorySnapshot;
struct Disk;
struct DriveHealth;
struct BatteryData;

struct HealthComponent {
    QString id;       // "cpu", "memory", "disk", "temp", "battery", "smart"
    QString label;    // "CPU", "MEM", "DSK", "TMP", "BAT", "HDD"
    int score;        // 0-100
    double weight;    // default weight (before redistribution)
    bool available;   // false if hardware not present
};

class HealthScoreCalculator
{
public:
    HealthScoreCalculator();

    void setCpuScore(int score);
    void setMemoryScore(int score);
    void setDiskScore(int score);
    void setTempScore(int score);
    void setBatteryScore(int score);
    void setSmartScore(int score);

    void setComponentAvailable(const QString &id, bool available);

    // SSO-29038: the single path from raw system data to component scores.
    // Tray, Mini Monitor, Dashboard tile and System Checkup all feed the
    // calculator through these so a given snapshot scores identically
    // everywhere. Each routes through HealthScoreInputs.
    void applyCpu(int coreCount, double load1MinAvg);
    void applyMemory(const MemorySnapshot &snap);
    void applyDisks(const QList<Disk> &disks);
    void applyTemp(double tempC);
    void applyBattery(const BatteryData &bat);
    // Also marks the SMART component available only when drives are present.
    void applyDrives(const QList<DriveHealth> &drives);

    int compositeScore() const;
    // Three bands, matching the Dashboard tile colours:
    // >= 75 "Excellent" (green), >= 40 "Good" (amber), else "Poor" (red).
    QString scoreLabel() const;
    QList<HealthComponent> components() const;

private:
    QList<HealthComponent> mComponents;
    int indexOfComponent(const QString &id) const;
};

#endif // HEALTH_SCORE_CALCULATOR_H
