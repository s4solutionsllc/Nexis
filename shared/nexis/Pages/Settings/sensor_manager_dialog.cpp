#include "sensor_manager_dialog.h"

#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include "Managers/info_manager.h"
#include "signal_mapper.h"

namespace {
const QChar kDash = QChar(0x2013);

QString celsius(double v) { return QString::number(v, 'f', 1) + QStringLiteral(" °C"); }

QTableWidgetItem *readOnly(const QString &text, const QString &tip = QString())
{
    auto *it = new QTableWidgetItem(text);
    it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    if (!tip.isEmpty())
        it->setToolTip(tip);
    return it;
}

QTableWidgetItem *checkItem(bool checked, bool enabled, const QString &tip)
{
    auto *it = new QTableWidgetItem;
    Qt::ItemFlags f = Qt::ItemIsUserCheckable | Qt::ItemIsSelectable;
    if (enabled)
        f |= Qt::ItemIsEnabled;
    it->setFlags(f);
    it->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
    it->setToolTip(tip);
    return it;
}
} // namespace

SensorManagerDialog::SensorManagerDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Manage Sensors"));
    setModal(true);
    resize(1000, 520);

    auto *root = new QVBoxLayout(this);

    auto *intro = new QLabel(tr(
        "Rename sensors, hide the ones you don't want to see, or keep them out of calculations "
        "(the temperature summary, health score and alerts). Sensors flagged as suspected junk "
        "— unconnected inputs that report impossible values — start excluded from "
        "calculations; tick \"In calculations\" to bring one back."), this);
    intro->setWordWrap(true);
    root->addWidget(intro);

    mTable = new QTableWidget(this);
    mTable->setColumnCount(ColCount);
    mTable->setHorizontalHeaderLabels({
        tr("Show"), tr("Name"), tr("In calculations"), tr("Current"), tr("Min / Max (session)"),
        tr("Chip / device"), tr("Raw label"), tr("Status")});
    mTable->verticalHeader()->setVisible(false);
    mTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    mTable->setSelectionMode(QAbstractItemView::SingleSelection);
    mTable->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    mTable->horizontalHeader()->setSectionResizeMode(ColName, QHeaderView::Stretch);
    mTable->horizontalHeader()->setStretchLastSection(true);
    root->addWidget(mTable, 1);

    mSummary = new QLabel(this);
    root->addWidget(mSummary);

    auto *buttons = new QDialogButtonBox(this);
    QPushButton *reset = buttons->addButton(tr("Reset to defaults"), QDialogButtonBox::ResetRole);
    QPushButton *close = buttons->addButton(QDialogButtonBox::Close);
    close->setDefault(true);
    root->addWidget(buttons);

    connect(reset, &QPushButton::clicked, this, &SensorManagerDialog::onResetClicked);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::accept);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    connect(mTable, &QTableWidget::itemChanged, this, &SensorManagerDialog::onItemChanged);

    mTimer = new QTimer(this);
    mTimer->setInterval(2000);
    connect(mTimer, &QTimer::timeout, this, &SensorManagerDialog::refreshValues);

    rebuild();
    mTimer->start();
}

void SensorManagerDialog::rebuild()
{
    mBuilding = true;
    InfoManager *im = InfoManager::ins();
    const QList<ThermalSensorStatus> temps = im->getThermalSensorStatuses();
    const QList<FanSensor> fans = im->getFanSensors();

    mTable->setRowCount(0);
    mRowIds.clear();
    mTable->setRowCount(temps.size() + fans.size());

    int junk = 0;
    for (int r = 0; r < temps.size(); ++r) {
        const ThermalSensorStatus &st = temps.at(r);
        const ThermalSensor &s = st.sensor;
        mRowIds << s.id;
        if (st.eval.junk.junk) ++junk;

        const QString idTip = tr("Sensor ID: %1").arg(s.id);
        mTable->setItem(r, ColShow, checkItem(!st.eval.hidden, true,
            tr("Show this sensor in pickers and lists")));

        auto *name = new QTableWidgetItem(st.displayName);
        name->setToolTip(idTip + QStringLiteral("\n") + tr("Double-click to rename. Clear the name to restore the default."));
        mTable->setItem(r, ColName, name);

        mTable->setItem(r, ColCalc, checkItem(st.eval.included, !st.eval.hidden,
            st.eval.hidden ? tr("Hidden sensors never feed calculations")
                           : tr("Include this sensor in the temperature summary, health score and alerts")));

        QString device = s.deviceName;
        if (!s.deviceModel.isEmpty())
            device += QStringLiteral(" ") + QString(kDash) + QStringLiteral(" ") + s.deviceModel;
        else if (!s.deviceKey.isEmpty())
            device += QStringLiteral(" (") + s.deviceKey + QStringLiteral(")");
        mTable->setItem(r, ColCurrent, readOnly(QString()));
        mTable->setItem(r, ColRange, readOnly(QString()));
        mTable->setItem(r, ColDevice, readOnly(device, idTip));
        mTable->setItem(r, ColRawLabel, readOnly(s.rawLabel.isEmpty() ? tr("(none)") : s.rawLabel));
        mTable->setItem(r, ColStatus, readOnly(QString()));
    }

    for (int i = 0; i < fans.size(); ++i) {
        const int r = temps.size() + i;
        mRowIds << QString();   // fans are listed for identification only
        const FanSensor &f = fans.at(i);
        mTable->setItem(r, ColShow, checkItem(true, false, tr("Fan sensors are listed for identification only")));
        mTable->setItem(r, ColName, readOnly(f.label, tr("Fan ID: %1").arg(f.id)));
        mTable->setItem(r, ColCalc, checkItem(false, false, tr("Fans are not part of any calculation")));
        mTable->setItem(r, ColCurrent, readOnly(QString("%1 RPM").arg(im->getFanSpeed(i))));
        mTable->setItem(r, ColRange, readOnly(QString(kDash)));
        mTable->setItem(r, ColDevice, readOnly(f.deviceName));
        mTable->setItem(r, ColRawLabel, readOnly(QString(kDash)));
        mTable->setItem(r, ColStatus, readOnly(tr("Fan")));
    }

    mSummary->setText(temps.isEmpty()
        ? tr("No temperature sensors found.")
        : tr("%n temperature sensor(s), %1 flagged as suspected junk.", nullptr, temps.size()).arg(junk));
    mBuilding = false;

    refreshValues();
    mTable->resizeColumnsToContents();
    mTable->horizontalHeader()->setSectionResizeMode(ColName, QHeaderView::Interactive);
    mTable->setColumnWidth(ColName, qMax(mTable->columnWidth(ColName), 260));
}

void SensorManagerDialog::refreshValues()
{
    if (mBuilding)
        return;
    const QList<ThermalSensorStatus> temps = InfoManager::ins()->getThermalSensorStatuses();
    mBuilding = true;
    for (int r = 0; r < temps.size() && r < mRowIds.size(); ++r) {
        const ThermalSensorStatus &st = temps.at(r);
        if (st.sensor.id != mRowIds.at(r))
            continue;   // sensor set changed underneath us; next rebuild fixes it
        mTable->item(r, ColCurrent)->setText(celsius(st.current));
        mTable->item(r, ColRange)->setText(
            QStringLiteral("%1 / %2").arg(celsius(st.stats.min), celsius(st.stats.max)));
        QString status;
        if (st.eval.junk.junk)
            status = QStringLiteral("⚠ ") + st.eval.junk.reason;
        else if (st.eval.hidden)
            status = tr("Hidden");
        mTable->item(r, ColStatus)->setText(status);
    }
    mBuilding = false;
}

void SensorManagerDialog::onItemChanged(QTableWidgetItem *item)
{
    if (mBuilding || !item)
        return;
    const int r = item->row();
    if (r < 0 || r >= mRowIds.size() || mRowIds.at(r).isEmpty())
        return;
    const QString id = mRowIds.at(r);

    InfoManager *im = InfoManager::ins();
    const QList<ThermalSensorStatus> all = im->getThermalSensorStatuses();
    const ThermalSensorStatus *cur = nullptr;
    for (const ThermalSensorStatus &st : all)
        if (st.sensor.id == id) { cur = &st; break; }
    if (!cur)
        return;

    SensorPref pref = cur->pref;
    switch (item->column()) {
    case ColShow:
        pref.hidden = item->checkState() != Qt::Checked;
        break;
    case ColName: {
        const QString text = item->text().trimmed().left(SensorPrefs::kMaxLabelLen);
        pref.label = (text == cur->sensor.label) ? QString() : text;
        break;
    }
    case ColCalc: {
        const bool wantIncluded = item->checkState() == Qt::Checked;
        const bool autoIncluded = !cur->eval.junk.junk;
        pref.calc = (wantIncluded == autoIncluded) ? SensorPref::Calc::Auto
                    : wantIncluded ? SensorPref::Calc::Include : SensorPref::Calc::Exclude;
        break;
    }
    default:
        return;
    }
    im->setSensorPref(id, pref);
    notifyChanged();

    // Show/Hide changes which other cells are editable; rebuild keeps them honest.
    if (item->column() == ColShow || item->column() == ColName)
        QTimer::singleShot(0, this, &SensorManagerDialog::rebuild);
    else
        refreshValues();
}

void SensorManagerDialog::onResetClicked()
{
    InfoManager::ins()->resetSensorPrefs();
    notifyChanged();
    rebuild();
}

void SensorManagerDialog::notifyChanged()
{
    emit SignalMapper::ins()->sigChangedSensorPrefs();
}
