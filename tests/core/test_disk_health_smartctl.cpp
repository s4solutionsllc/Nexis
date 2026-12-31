#include <QTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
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

    QString writeFakeSmartctl(const QByteArray &body) { return writeFakeTool("smartctl", body); }

    QString writeFakeTool(const QString &name, const QByteArray &body)
    {
        const QString path = mSbinDir.filePath(name);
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

    static DriveHealth backgroundRead(const QString &instanceId = QStringLiteral("drive-a"))
    {
        DriveHealth drive = nvmeDrive();
        drive.instanceId = instanceId;
        drive.needsElevation = true;
        DiskHealthInfo::deriveHealthVerdict(drive);
        return drive;
    }

    // One background read, then an Unlock that reports 2% endurance used.
    void unlock(DiskHealthInfoLinux &info, bool batch)
    {
        writeFakeTool("pkexec",
            "echo '{\"device\":{\"type\":\"nvme\"},"
            "\"nvme_smart_health_information_log\":{\"percentage_used\":2}}'\n");
        info.setDrives({backgroundRead()});
        if (batch)
            info.refreshHealthElevatedBatch({"/dev/nvme0n1"});
        else
            info.refreshHealthElevated("/dev/nvme0n1");
    }

private slots:
    void initTestCase() { mSavedPath = qgetenv("PATH"); }
    void init() { qputenv("PATH", mEmptyDir.path().toLocal8Bit()); }
    void cleanup()
    {
        qputenv("PATH", mSavedPath);
        QFile::remove(mSbinDir.filePath("smartctl"));
        QFile::remove(mSbinDir.filePath("pkexec"));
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

    void unlockedReadingSurvivesEmptyBackgroundReads_data()
    {
        QTest::addColumn<bool>("batch");
        QTest::newRow("one drive") << false;
        QTest::newRow("all drives") << true;
    }

    void unlockedReadingSurvivesEmptyBackgroundReads()
    {
        QFETCH(bool, batch);
        writeFakeSmartctl("exit 2\n");
        qputenv("PATH", mSbinDir.path().toLocal8Bit());
        DiskHealthInfoLinux info;
        unlock(info, batch);

        for (int tick = 0; tick < 2; ++tick) {
            info.setDrives({backgroundRead()});
            const DriveHealth drive = info.getDrives().constFirst();
            QCOMPARE(drive.healthPercent, 98);
            QCOMPARE(drive.healthVerdict, QStringLiteral("Good"));
            QVERIFY(!drive.needsElevation);
        }
    }

    void newerDataReplacesUnlockedReading()
    {
        writeFakeSmartctl("exit 2\n");
        qputenv("PATH", mSbinDir.path().toLocal8Bit());
        DiskHealthInfoLinux info;
        unlock(info, false);

        DriveHealth newer = backgroundRead();
        newer.needsElevation = false;
        newer.percentageUsed = 5;
        DiskHealthInfo::deriveHealthVerdict(newer);
        info.setDrives({newer});
        QCOMPARE(info.getDrives().constFirst().healthPercent, 95);

        info.setDrives({backgroundRead()});
        QCOMPARE(info.getDrives().constFirst().healthPercent, 95);
    }

    void unlockedReadingIsNotShownForAnotherDrive()
    {
        writeFakeSmartctl("exit 2\n");
        qputenv("PATH", mSbinDir.path().toLocal8Bit());
        DiskHealthInfoLinux info;
        unlock(info, false);

        info.setDrives({backgroundRead("drive-b")});
        QVERIFY(!info.getDrives().constFirst().hasSmartData());
        info.setDrives({backgroundRead()});
        QVERIFY(!info.getDrives().constFirst().hasSmartData());
    }

    void unlockedReadingIsDroppedWithItsDrive()
    {
        writeFakeSmartctl("exit 2\n");
        qputenv("PATH", mSbinDir.path().toLocal8Bit());
        DiskHealthInfoLinux info;
        unlock(info, false);

        info.setDrives({});
        info.setDrives({backgroundRead()});
        QVERIFY(!info.getDrives().constFirst().hasSmartData());
    }

    void permanentAccessGrant_data()
    {
        // struct vfs_cap_data, revision 2: magic_etc, then the permitted mask.
        const QByteArray rawIoAndDacOverride = QByteArray::fromHex("0100000202000200") + QByteArray(12, '\0');
        const QByteArray rawIoOnly = QByteArray::fromHex("0100000200000200") + QByteArray(12, '\0');
        QTest::addColumn<QByteArray>("capability");
        QTest::addColumn<bool>("granted");
        QTest::newRow("granted by Nexis") << rawIoAndDacOverride << true;
        QTest::newRow("no file capability") << QByteArray() << false;
        QTest::newRow("without cap_dac_override") << rawIoOnly << false;
    }

    void permanentAccessGrant()
    {
        QFETCH(QByteArray, capability);
        QFETCH(bool, granted);
        const QString real = writeFakeSmartctl("exit 0\n");
        QTemporaryDir linkDir;
        const QString link = linkDir.filePath("smartctl");
        QVERIFY(QFile::link(real, link));

        const auto read = [&](const QString &path) {
            return path == QFileInfo(real).canonicalFilePath() ? capability : QByteArray();
        };
        QCOMPARE(DiskHealthInfoLinux::grantedSmartctlPath(link, read),
                 granted ? QFileInfo(real).canonicalFilePath() : QString());
    }

    void fileWithoutCapabilityIsNotReported()
    {
        QVERIFY(DiskHealthInfoLinux::grantedSmartctlPath(writeFakeSmartctl("exit 0\n")).isEmpty());
        QVERIFY(DiskHealthInfoLinux::grantedSmartctlPath(QString()).isEmpty());
    }

    void identityChangesWhenTheNameIsReused()
    {
        QTemporaryDir block;
        const auto write = [&block](const QString &name, const QByteArray &value) {
            QFile file(block.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(value);
        };
        write("diskseq", "7\n");
        write("size", "1000\n");
        const QString first = DiskHealthInfoLinux::driveIdentity(block.path());
        QCOMPARE(DiskHealthInfoLinux::driveIdentity(block.path()), first);

        write("diskseq", "8\n");
        QVERIFY(DiskHealthInfoLinux::driveIdentity(block.path()) != first);
    }
};

QTEST_MAIN(TestDiskHealthSmartctl)
#include "test_disk_health_smartctl.moc"
