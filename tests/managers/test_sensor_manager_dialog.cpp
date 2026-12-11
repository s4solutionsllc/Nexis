#include <QTest>
#include <QSignalSpy>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>

#include "Managers/info_manager.h"
#include "Managers/setting_manager.h"
#include "Pages/Settings/sensor_manager_dialog.h"
#include "signal_mapper.h"

// SSO-29041: the dialog drives InfoManager's sensor preferences end to end.
// Runs against whatever hwmon sensors the host has; with none it only checks
// that the dialog constructs.
class TestSensorManagerDialog : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
    void hideRenameExcludeAndReset();
};

void TestSensorManagerDialog::hideRenameExcludeAndReset()
{
    InfoManager *im = InfoManager::ins();
    im->resetSensorPrefs();

    SensorManagerDialog dlg;
    auto *table = dlg.findChild<QTableWidget *>();
    QVERIFY(table);

    const QList<ThermalSensorStatus> before = im->getThermalSensorStatuses();
    if (before.isEmpty())
        QSKIP("host exposes no hwmon temperature sensors");
    QCOMPARE(table->rowCount() >= before.size(), true);

    QSignalSpy changed(SignalMapper::ins(), &SignalMapper::sigChangedSensorPrefs);
    const QString id = before.first().sensor.id;
    const int visibleBefore = im->getThermalSensors().size();

    // Rename (column 1).
    table->item(0, 1)->setText("My Friendly Sensor");
    QCOMPARE(im->getThermalSensorStatuses().first().displayName, QStringLiteral("My Friendly Sensor"));
    QCOMPARE(changed.count(), 1);

    // Exclude from calculations (column 2) — still listed, never summarised.
    QTest::qWait(10);   // the rename schedules a rebuild
    table->item(0, 2)->setCheckState(Qt::Unchecked);
    bool listed = false;
    for (const ThermalSensor &s : im->getThermalSensors())
        if (s.id == id) { listed = true; QVERIFY(s.excludedFromCalc); QCOMPARE(s.label, QStringLiteral("My Friendly Sensor")); }
    QVERIFY(listed);

    // Hide (column 0) — gone from the picker list, no restart needed.
    QTest::qWait(10);
    table->item(0, 0)->setCheckState(Qt::Unchecked);
    QCOMPARE(im->getThermalSensors().size(), visibleBefore - 1);
    for (const ThermalSensor &s : im->getThermalSensors())
        QVERIFY(s.id != id);
    const ThermalSummary hiddenSummary = im->getThermalSummary();
    if (hiddenSummary.isValid())
        QVERIFY(hiddenSummary.maxIndex >= 0 && hiddenSummary.maxIndex < im->getThermalSensors().size());

    // Persisted by stable id.
    QVERIFY(SettingManager::ins()->getSensorPreferences().contains(id));

    // Reset to defaults.
    QTest::qWait(10);
    for (QPushButton *b : dlg.findChildren<QPushButton *>())
        if (b->text() == QStringLiteral("Reset to defaults")) b->click();
    QCOMPARE(im->getThermalSensors().size(), visibleBefore);
    QCOMPARE(SettingManager::ins()->getSensorPreferences(), QStringLiteral("{}"));
}

QTEST_MAIN(TestSensorManagerDialog)
#include "test_sensor_manager_dialog.moc"
