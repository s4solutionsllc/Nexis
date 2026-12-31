#include <QTest>
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QFile>
#include <QPushButton>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThreadPool>
#include <QTimer>
#include "Managers/info_manager.h"
#include "Pages/HardwareInfo/hardware_info_page.h"

// GH#649: unlocking drives reads them and changes nothing on the system.
class TestSmartUnlockElevation : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir mBin;

    void writeFakeTool(const QString &name, const QByteArray &body)
    {
        QFile file(mBin.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("#!/bin/sh\n" + body);
        file.close();
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }

    static QByteArray readAll(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        // The stand-in pkexec only records its arguments; it runs nothing.
        writeFakeTool("pkexec", "printf '%s\\n' \"$@\" > '" + mBin.filePath("args").toLocal8Bit() + "'\n");
        writeFakeTool("smartctl", "exit 2\n");
        qputenv("PATH", mBin.path().toLocal8Bit() + ':' + qgetenv("PATH"));
    }

    void unlockAllOnlyReadsDrives()
    {
        DriveHealth drive;
        drive.devicePath = QStringLiteral("/dev/sda");
        drive.deviceName = QStringLiteral("sda");
        drive.driveType = DriveHealth::SATA_SSD;
        drive.healthVerdict = QStringLiteral("Unknown");
        drive.needsElevation = true;
        InfoManager::ins()->setDriveHealth({drive});

        HardwareInfoPage page(nullptr, InfoManager::ins());
        page.show();

        QPushButton *unlockAll = nullptr;
        const auto findUnlockAll = [&] {
            for (QPushButton *button : page.findChildren<QPushButton *>()) {
                if (button->text() == QLatin1String("Unlock All Drives"))
                    unlockAll = button;
            }
            return unlockAll != nullptr;
        };
        QTRY_VERIFY(findUnlockAll());

        // Accept the confirmation with every option it offers turned on.
        QTimer dialogDriver;
        connect(&dialogDriver, &QTimer::timeout, this, [&] {
            if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                dialogDriver.stop();
                for (QCheckBox *option : dialog->findChildren<QCheckBox *>())
                    option->setChecked(true);
                dialog->accept();
            }
        });
        dialogDriver.start(10);
        unlockAll->click();

        QTRY_VERIFY(readAll(mBin.filePath("args")).contains("smartctl -j -a /dev/sda"));
        const QByteArray elevated = readAll(mBin.filePath("args"));
        QVERIFY2(!elevated.contains("setcap"), elevated.constData());

        QThreadPool::globalInstance()->waitForDone();
        QCoreApplication::processEvents();
    }
};

QTEST_MAIN(TestSmartUnlockElevation)
#include "test_smart_unlock_elevation.moc"
