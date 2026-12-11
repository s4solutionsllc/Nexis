#pragma once

#include <QDialog>
#include <QList>

class QTableWidget;
class QTableWidgetItem;
class QTimer;
class QLabel;

// SSO-29041: lists every discovered temperature (and fan) sensor so the user
// can identify it, give it a friendly name, hide it from pickers/lists, and
// keep it out of calculations (summary, health score, alerts). Suspected junk
// sensors (floating Super-I/O inputs, constant 0 C, ...) are flagged and start
// excluded from calculations; the user can re-enable them.
class SensorManagerDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SensorManagerDialog(QWidget *parent = nullptr);

private slots:
    void onItemChanged(QTableWidgetItem *item);
    void onResetClicked();
    void refreshValues();

private:
    enum Column { ColShow, ColName, ColCalc, ColCurrent, ColRange, ColDevice, ColRawLabel, ColStatus, ColCount };

    void rebuild();
    void notifyChanged();

    QTableWidget *mTable = nullptr;
    QLabel *mSummary = nullptr;
    QTimer *mTimer = nullptr;
    QStringList mRowIds;        // sensor id per row (temps first, fans after as empty ids)
    bool mBuilding = false;
};
