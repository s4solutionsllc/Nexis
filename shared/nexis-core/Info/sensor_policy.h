#ifndef SENSOR_POLICY_H
#define SENSOR_POLICY_H

// SSO-29041: per-sensor user preferences (rename / hide / exclude from
// calculations), session statistics, and the "junk sensor" heuristics.
// Pure logic with no Qt GUI or settings dependency so it is unit-testable.

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include "Info/thermal_info.h"
#include "nexis-core_global.h"

// What the user told us about one sensor. Anything left at its default is not stored.
struct SensorPref {
    enum class Calc { Auto, Include, Exclude };   // Auto = follow the junk heuristics
    QString label;                  // friendly name; empty = use the discovered label
    bool hidden = false;            // hide from pickers/lists; implies excluded from calculations
    Calc calc = Calc::Auto;

    bool isDefault() const { return label.isEmpty() && !hidden && calc == Calc::Auto; }
};

class NEXISCORESHARED_EXPORT SensorPrefs
{
public:
    SensorPref get(const QString &id) const { return mPrefs.value(id); }
    void set(const QString &id, const SensorPref &pref);   // a default pref removes the entry
    void clear() { mPrefs.clear(); }
    bool isEmpty() const { return mPrefs.isEmpty(); }
    int size() const { return mPrefs.size(); }
    QStringList ids() const { return mPrefs.keys(); }

    // {"<id>": {"label": "...", "hidden": true, "calc": "include"|"exclude"}, ...}
    // Malformed or oversized input yields empty/partial prefs, never a crash.
    QString toJson() const;
    static SensorPrefs fromJson(const QString &json);
    // Strict check used by the settings-bundle importer. On failure *why says what.
    static bool validateJson(const QString &json, QString *why);

    static constexpr int kMaxEntries = 1000;
    static constexpr int kMaxLabelLen = 100;
    static constexpr int kMaxIdLen = 256;

private:
    QHash<QString, SensorPref> mPrefs;
};

// Running statistics for one sensor over this session.
struct NEXISCORESHARED_EXPORT SensorStats {
    int samples = 0;
    double last = 0.0;
    double min = 0.0;
    double max = 0.0;
    int jumps = 0;          // consecutive-sample deltas larger than kJumpC within kJumpWindowMs
    bool varied = false;    // true once two different readings were seen
    qint64 lastMs = -1;

    static constexpr double kJumpC = 40.0;
    static constexpr qint64 kJumpWindowMs = 10000;

    void observe(double celsius, qint64 nowMs);
};

struct SensorJunkVerdict {
    bool junk = false;
    QString reason;
};

struct SensorEvaluation {
    bool hidden = false;       // not shown in pickers/lists
    bool included = true;      // may feed summary / health score / alerts
    SensorJunkVerdict junk;
};

// One row of the sensor management view.
struct ThermalSensorStatus {
    ThermalSensor sensor;       // as discovered (label = discovered name)
    QString displayName;        // user's friendly name, else the discovered label
    double current = 0.0;       // latest reading, C
    SensorStats stats;
    SensorPref pref;
    SensorEvaluation eval;
};

class NEXISCORESHARED_EXPORT SensorPolicy
{
public:
    // Is this hwmon chip a Super-I/O / board monitor, where unconnected
    // inputs float to arbitrary values (nct6798, it8688, ...)?
    static bool isSuperIoChip(const QString &deviceName);

    // Heuristics: constant/impossible readings, calibration values, floating
    // Super-I/O inputs, repeated implausible jumps. Every rule works on
    // session min/max (sticky), so a verdict does not flicker with the value.
    static SensorJunkVerdict classify(const ThermalSensor &sensor, const SensorStats &stats);

    // Combine the heuristics with the user's choice. Hidden always wins: a
    // hidden sensor never feeds a calculation.
    static SensorEvaluation evaluate(const ThermalSensor &sensor, const SensorStats &stats,
                                     const SensorPref &pref);

    // Summary over only the included sensors; maxIndex keeps indexing the
    // input lists. `readings` and `evals` must be the same length.
    static ThermalSummary summarize(const QList<double> &readings,
                                    const QList<SensorEvaluation> &evals);
};

#endif // SENSOR_POLICY_H
