#ifndef HARDWARE_INFO_PAGE_H
#define HARDWARE_INFO_PAGE_H

#include <QWidget>
#include <QTableWidget>
#include <QPushButton>

#include "Managers/info_manager.h"
#include <Info/disk_health_info.h>

namespace Ui {
    class HardwareInfoPage;
}

class HardwareInfoPage : public QWidget
{
    Q_OBJECT

public:
    explicit HardwareInfoPage(QWidget *parent = nullptr,
                              InfoManager *infoManager = nullptr);
    ~HardwareInfoPage();

protected:
    void showEvent(QShowEvent *event) override;

private slots:
    void init();
    void on_btnExportReport_clicked();
    void on_btnExportHtmlReport_clicked();
    void onCopyGpuDiagnostics();
    void onUnlockSmartDrive(const QString &devicePath);
    void onUnlockAllDrives();
    void onDiskHealthUpdated(const QList<DriveHealth> &drives);

private:
    void populateSystem();
    void populateProcessor();
    void populateGraphics();
    void populateMemory();
    void populateBattery();
    void populateFans();
    void populateStorage();

    void addRow(QTableWidget *table, const QString &label, const QString &value);
    void addDriveGroupHeaderRow(QTableWidget *table, const QString &label, const QString &value);
    void addDriveDetailRow(QTableWidget *table, const QString &label, const QString &value);
    void fitTableHeight(QTableWidget *table);
    void refreshThemeColors();
    void repopulateStorage();
    QString buildHtmlReport() const;
    static QString tableToHtml(QTableWidget *table, const QString &title);

    struct HealthItem {
        QTableWidgetItem *item;
        QString verdict;
    };

private:
    Ui::HardwareInfoPage *ui;
    InfoManager *im;
    QList<HealthItem> mHealthItems;
    // DS §4 (SSO-13735): key/value label cells get an explicit @color06
    // foreground (Qt QSS has no per-column ::item selector) — tracked here so
    // refreshThemeColors() can re-resolve it on theme switch.
    QList<QTableWidgetItem *> mLabelItems;
    QList<DriveHealth> mStorageDrives;
    // FR-98: populate work (SMART / sysctl / battery / fan I/O) runs on
    // first showEvent rather than at construction time.
    bool mPopulated = false;
    QPushButton *mBtnManageSensors = nullptr;
};

#endif // HARDWARE_INFO_PAGE_H
