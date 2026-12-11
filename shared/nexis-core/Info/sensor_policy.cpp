#include "sensor_policy.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <cmath>
#include <limits>

// ── SensorPrefs ──────────────────────────────────────────────────────────

void SensorPrefs::set(const QString &id, const SensorPref &pref)
{
    if (id.isEmpty())
        return;
    if (pref.isDefault())
        mPrefs.remove(id);
    else
        mPrefs.insert(id, pref);
}

QString SensorPrefs::toJson() const
{
    QJsonObject root;
    for (auto it = mPrefs.cbegin(); it != mPrefs.cend(); ++it) {
        QJsonObject o;
        if (!it->label.isEmpty())
            o.insert(QStringLiteral("label"), it->label);
        if (it->hidden)
            o.insert(QStringLiteral("hidden"), true);
        if (it->calc == SensorPref::Calc::Include)
            o.insert(QStringLiteral("calc"), QStringLiteral("include"));
        else if (it->calc == SensorPref::Calc::Exclude)
            o.insert(QStringLiteral("calc"), QStringLiteral("exclude"));
        root.insert(it.key(), o);
    }
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
}

namespace {
bool parseEntry(const QString &id, const QJsonValue &v, SensorPref *out, QString *why)
{
    if (id.isEmpty() || id.size() > SensorPrefs::kMaxIdLen) {
        if (why) *why = QStringLiteral("invalid sensor id");
        return false;
    }
    if (!v.isObject()) {
        if (why) *why = QStringLiteral("%1: expected an object").arg(id);
        return false;
    }
    const QJsonObject o = v.toObject();
    SensorPref p;
    if (o.contains("label")) {
        if (!o.value("label").isString()) {
            if (why) *why = QStringLiteral("%1: label must be text").arg(id);
            return false;
        }
        p.label = o.value("label").toString().trimmed();
        if (p.label.size() > SensorPrefs::kMaxLabelLen) {
            if (why) *why = QStringLiteral("%1: label too long").arg(id);
            return false;
        }
        for (const QChar c : p.label)
            if (c.category() == QChar::Other_Control) {
                if (why) *why = QStringLiteral("%1: label has control characters").arg(id);
                return false;
            }
    }
    if (o.contains("hidden")) {
        if (!o.value("hidden").isBool()) {
            if (why) *why = QStringLiteral("%1: hidden must be true/false").arg(id);
            return false;
        }
        p.hidden = o.value("hidden").toBool();
    }
    if (o.contains("calc")) {
        const QString c = o.value("calc").toString();
        if (c == QLatin1String("include"))      p.calc = SensorPref::Calc::Include;
        else if (c == QLatin1String("exclude")) p.calc = SensorPref::Calc::Exclude;
        else {
            if (why) *why = QStringLiteral("%1: calc must be include or exclude").arg(id);
            return false;
        }
    }
    *out = p;
    return true;
}
} // namespace

SensorPrefs SensorPrefs::fromJson(const QString &json)
{
    SensorPrefs prefs;
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isObject())
        return prefs;
    const QJsonObject root = doc.object();
    for (auto it = root.constBegin(); it != root.constEnd(); ++it) {
        if (prefs.size() >= kMaxEntries)
            break;
        SensorPref p;
        if (parseEntry(it.key(), it.value(), &p, nullptr))
            prefs.set(it.key(), p);
    }
    return prefs;
}

bool SensorPrefs::validateJson(const QString &json, QString *why)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isObject()) {
        if (why) *why = QStringLiteral("expected an object keyed by sensor id");
        return false;
    }
    const QJsonObject root = doc.object();
    if (root.size() > kMaxEntries) {
        if (why) *why = QStringLiteral("too many entries");
        return false;
    }
    for (auto it = root.constBegin(); it != root.constEnd(); ++it) {
        SensorPref p;
        if (!parseEntry(it.key(), it.value(), &p, why))
            return false;
    }
    return true;
}

// ── SensorStats ──────────────────────────────────────────────────────────

void SensorStats::observe(double celsius, qint64 nowMs)
{
    if (!std::isfinite(celsius))
        return;
    if (samples == 0) {
        min = max = celsius;
    } else {
        if (celsius != last)
            varied = true;
        if (std::fabs(celsius - last) > kJumpC && lastMs >= 0 && nowMs - lastMs <= kJumpWindowMs)
            ++jumps;
        min = std::min(min, celsius);
        max = std::max(max, celsius);
    }
    last = celsius;
    lastMs = nowMs;
    ++samples;
}

// ── SensorPolicy ─────────────────────────────────────────────────────────

bool SensorPolicy::isSuperIoChip(const QString &deviceName)
{
    static const QRegularExpression re(
        QStringLiteral("^(nct\\d|it8\\d|it87|f7\\d{3}|f718|w836|w837|w8379|sch\\d|dme1737|smsc47|lm7[89]|lm8[05]|adt7|max6|gl5)"),
        QRegularExpression::CaseInsensitiveOption);
    return re.match(deviceName).hasMatch();
}

SensorJunkVerdict SensorPolicy::classify(const ThermalSensor &s, const SensorStats &st)
{
    SensorJunkVerdict v;
    auto flag = [&v](const QString &why) { v.junk = true; v.reason = why; return v; };

    static const QRegularExpression calib(
        QStringLiteral("calibration"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression auxtin(
        QStringLiteral("^AUXTIN\\d*$"), QRegularExpression::CaseInsensitiveOption);

    // Calibration offsets are reported in the temp slot but are not temperatures.
    if (calib.match(s.rawLabel).hasMatch())
        return flag(QStringLiteral("Calibration value, not a temperature"));

    if (st.samples < 1)
        return v;

    // Exactly 0 for the whole session: unconnected / not wired.
    if (st.min == 0.0 && st.max == 0.0)
        return flag(QStringLiteral("Always reads 0 °C (not connected)"));

    // Never above freezing: an unconnected input pulled negative.
    if (st.max < 0.0)
        return flag(QStringLiteral("Negative reading (%1 °C)").arg(st.last, 0, 'f', 0));

    if (st.jumps >= 3)
        return flag(QStringLiteral("Erratic: repeated jumps of more than %1 °C").arg(int(SensorStats::kJumpC)));

    if (isSuperIoChip(s.deviceName)) {
        // Floating auxiliary inputs read far outside a real case/VRM range.
        if (auxtin.match(s.rawLabel).hasMatch() && (st.max > 80.0 || st.min < 10.0))
            return flag(QStringLiteral("Floating input (reads %1 °C)").arg(st.last, 0, 'f', 0));
        if (s.critTemp > 0.0 && st.max > s.critTemp)
            return flag(QStringLiteral("Reads above its own critical limit (%1 °C)").arg(s.critTemp, 0, 'f', 0));
        if (st.samples >= 30 && !st.varied)
            return flag(QStringLiteral("Never changes (%1 °C)").arg(st.last, 0, 'f', 0));
    }
    return v;
}

SensorEvaluation SensorPolicy::evaluate(const ThermalSensor &sensor, const SensorStats &stats,
                                        const SensorPref &pref)
{
    SensorEvaluation e;
    e.junk = classify(sensor, stats);
    e.hidden = pref.hidden;
    switch (pref.calc) {
    case SensorPref::Calc::Include: e.included = true; break;
    case SensorPref::Calc::Exclude: e.included = false; break;
    case SensorPref::Calc::Auto:    e.included = !e.junk.junk; break;
    }
    if (e.hidden)
        e.included = false;
    return e;
}

ThermalSummary SensorPolicy::summarize(const QList<double> &readings,
                                       const QList<SensorEvaluation> &evals)
{
    QList<double> masked = readings;
    for (int i = 0; i < masked.size(); ++i)
        if (i >= evals.size() || !evals.at(i).included)
            masked[i] = std::numeric_limits<double>::quiet_NaN();   // summarize() skips non-finite
    return ThermalInfo::summarize(masked);
}
