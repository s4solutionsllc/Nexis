#include <QTest>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include "disk_health_info_linux.h"

// GH#649: a missing smartctl must not read as "the drive reported nothing",
// and an installed one must be found outside the user's PATH.
class TestDiskHealthSmartctl : public QObject
{
    Q_OBJECT

private:
    QByteArray mSavedPath;
    QTemporaryDir mEmptyDir; // stands in for a PATH without smartctl
    QTemporaryDir mSbinDir;

    QString writeFakeSmartctl(const QByteArray &body)
    {
        const QString path = mSbinDir.filePath("smartctl");
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return QString();
        file.write("#!/bin/sh\n" + body);
        file.close();
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        return path;
    }

    static DriveHealth nvmeDrive()
    {
        DriveHealth drive;
        drive.devicePath = QStringLiteral("/dev/nvme0n1");
        drive.driveType = DriveHealth::NVMe;
        return drive;
    }

private slots:
    void initTestCase() { mSavedPath = qgetenv("PATH"); }
    void init() { qputenv("PATH", mEmptyDir.path().toLocal8Bit()); }
    void cleanup()
    {
        qputenv("PATH", mSavedPath);
        QFile::remove(mSbinDir.filePath("smartctl"));
    }

    void findsSmartctlOutsidePath()
    {
        const QString fake = writeFakeSmartctl("exit 0\n");
        QCOMPARE(DiskHealthInfoLinux::findSmartctl({mSbinDir.path()}), fake);
    }

    void prefersSmartctlOnPath()
    {
        const QString fake = writeFakeSmartctl("exit 0\n");
        qputenv("PATH", mSbinDir.path().toLocal8Bit());
        QCOMPARE(DiskHealthInfoLinux::findSmartctl({mEmptyDir.path()}), fake);
    }

    void reportsNothingWhenNotInstalled()
    {
        QVERIFY(DiskHealthInfoLinux::findSmartctl({mEmptyDir.path()}).isEmpty());
        QVERIFY(DiskHealthInfoLinux::findSmartctl({}).isEmpty());
    }

    void missingSmartctlIsFlagged()
    {
        DriveHealth drive = nvmeDrive();
        DiskHealthInfoLinux::readSmartData(drive, QString());
        QVERIFY(drive.smartctlMissing);
        QVERIFY(!drive.hasSmartData());
    }

    void presentSmartctlWithNoDataIsNotFlaggedMissing()
    {
        DriveHealth drive = nvmeDrive();
        DiskHealthInfoLinux::readSmartData(drive, writeFakeSmartctl("echo '{}'\n"));
        QVERIFY(!drive.smartctlMissing);
        QVERIFY(!drive.hasSmartData());
    }

    void readsDataFromSmartctlOutsidePath()
    {
        writeFakeSmartctl("echo '{\"smart_status\":{\"passed\":true}}'\n");
        DriveHealth drive = nvmeDrive();
        DiskHealthInfoLinux::readSmartData(drive, DiskHealthInfoLinux::findSmartctl({mSbinDir.path()}));
        QVERIFY(drive.smartStatusKnown);
        QVERIFY(!drive.needsElevation);
    }

    void permissionErrorAsksForElevation()
    {
        DriveHealth drive = nvmeDrive();
        DiskHealthInfoLinux::readSmartData(drive, writeFakeSmartctl("exit 2\n"));
        QVERIFY(drive.needsElevation);
        QVERIFY(!drive.smartctlMissing);
    }
};

QTEST_MAIN(TestDiskHealthSmartctl)
#include "test_disk_health_smartctl.moc"
