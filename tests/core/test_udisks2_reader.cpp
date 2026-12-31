#include <QTest>
#include <QDBusArgument>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusServer>
#include <QDBusVirtualObject>
#include <QDateTime>
#include <QFile>
#include <QMutex>
#include <QSemaphore>
#include <QTemporaryDir>
#include <QThread>

#include <limits>
#include <memory>

#include "disk_health_info_linux.h"
#include "udisks2_reader.h"

// GH#649: drive health comes from UDisks2 without a password. The replies below
// use the D-Bus types and keys of UDisks2 2.10.1, served over a private
// peer-to-peer connection; they hold no real drive's data.

struct WireAttribute {
    uchar id;
    QString name;
    ushort flags;
    int value, worst, threshold;
    qlonglong pretty;
    int unit;
    QVariantMap expansion;
};
using WireAttributes = QList<WireAttribute>;
using WireInterfaces = QMap<QString, QVariantMap>;
using WireObjects = QMap<QDBusObjectPath, WireInterfaces>;
Q_DECLARE_METATYPE(WireAttribute)
Q_DECLARE_METATYPE(WireAttributes)
Q_DECLARE_METATYPE(WireInterfaces)
Q_DECLARE_METATYPE(WireObjects)

QDBusArgument &operator<<(QDBusArgument &arg, const WireAttribute &a)
{
    arg.beginStructure();
    arg << a.id << a.name << a.flags << a.value << a.worst << a.threshold << a.pretty << a.unit
        << a.expansion;
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, WireAttribute &a)
{
    arg.beginStructure();
    arg >> a.id >> a.name >> a.flags >> a.value >> a.worst >> a.threshold >> a.pretty >> a.unit
        >> a.expansion;
    arg.endStructure();
    return arg;
}

namespace {
const QString kRoot = QStringLiteral("/org/freedesktop/UDisks2");
const QString kBlock = QStringLiteral("org.freedesktop.UDisks2.Block");
const QString kAta = QStringLiteral("org.freedesktop.UDisks2.Drive.Ata");
const QString kNvme = QStringLiteral("org.freedesktop.UDisks2.NVMe.Controller");
const QString kManager = QStringLiteral("org.freedesktop.UDisks2.Manager");
constexpr qulonglong kReadAt = 1760000000; // a time in the past

template <typename T> QVariant wire(T value) { return QVariant::fromValue<T>(value); }
} // namespace

class FakeUDisks2 : public QDBusVirtualObject
{
    Q_OBJECT
public:
    enum Mode { Reply, Error, Silent, WrongType };

    QMutex mutex;
    WireObjects objects;
    QMap<QString, QVariant> attributes; // by drive object path
    Mode managed = Reply;
    Mode smart = Reply;
    QStringList calls;

    QString introspect(const QString &) const override { return QString(); }

    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override
    {
        QMutexLocker locker(&mutex);
        calls << message.interface() + '.' + message.member();
        const bool listing = message.member() == QLatin1String("GetManagedObjects");
        switch (listing ? managed : smart) {
        case Silent:
            message.setDelayedReply(true);
            return true;
        case Error:
            connection.send(message.createErrorReply(
                listing ? QStringLiteral("org.freedesktop.DBus.Error.ServiceUnknown")
                        : QStringLiteral("org.freedesktop.UDisks2.Error.Failed"),
                QStringLiteral("SMART data not collected")));
            return true;
        case WrongType:
            connection.send(message.createReply(QStringLiteral("Good")));
            return true;
        case Reply:
            break;
        }
        connection.send(message.createReply(
            listing ? QVariant::fromValue(objects) : attributes.value(message.path())));
        return true;
    }
};

class TestUDisks2Reader : public QObject
{
    Q_OBJECT

private:
    QThread mThread;
    std::unique_ptr<QDBusServer> mServer;
    FakeUDisks2 *mFake = nullptr;
    QSemaphore mConnected;
    QTemporaryDir mBin;
    QByteArray mSavedPath;

    static QDBusConnection bus() { return QDBusConnection(QStringLiteral("fake-udisks2")); }

    static QString drivePath(const QString &name) { return kRoot + "/drives/" + name; }

    void addDisk(const QString &name, const QString &interface, const QVariantMap &properties,
                 const QVariant &smartReply)
    {
        const QString drive = drivePath(name);
        mFake->objects[QDBusObjectPath(drive)][interface] = properties;
        mFake->objects[QDBusObjectPath(kRoot + "/block_devices/" + name)][kBlock] = {
            {"Device", QByteArray("/dev/" + name.toLatin1() + '\0')},
            {"Drive", wire(QDBusObjectPath(drive))}};
        // A partition links to the same drive and must not be matched.
        mFake->objects[QDBusObjectPath(kRoot + "/block_devices/" + name + "p1")][kBlock] = {
            {"Device", QByteArray("/dev/" + name.toLatin1() + "p1" + '\0')},
            {"Drive", wire(QDBusObjectPath(drive))}};
        mFake->attributes[drive] = smartReply;
    }

    static QVariantMap nvmeProperties(const QStringList &warnings = {})
    {
        return {{"SmartUpdated", wire<qulonglong>(kReadAt)},
                {"SmartCriticalWarning", warnings},
                {"SmartPowerOnHours", wire<qulonglong>(1234)},
                {"SmartTemperature", wire<ushort>(312)}};
    }

    static QVariantMap nvmeAttributes()
    {
        return {{"avail_spare", wire<uchar>(100)},
                {"spare_thresh", wire<uchar>(10)},
                {"percent_used", wire<uchar>(3)},
                {"total_data_read", wire<qulonglong>(512000ULL * 2000)},
                {"total_data_written", wire<qulonglong>(512000ULL * 1000)},
                {"power_cycles", wire<qulonglong>(42)},
                {"unsafe_shutdowns", wire<qulonglong>(2)},
                {"media_errors", wire<qulonglong>(0)},
                {"temp_sensors", wire(QList<ushort>{312, 0})}};
    }

    static QVariantMap ataProperties(bool failing = false, qlonglong badSectors = 0)
    {
        return {{"SmartUpdated", wire<qulonglong>(kReadAt)},
                {"SmartFailing", failing},
                {"SmartTemperature", 308.15},
                {"SmartPowerOnSeconds", wire<qulonglong>(7200)},
                {"SmartNumBadSectors", wire<qlonglong>(badSectors)}};
    }

    static WireAttribute attribute(uchar id, qlonglong pretty, int unit, int value = 100)
    {
        return {id, QStringLiteral("attribute"), 0, value, value, 0, pretty, unit, {}};
    }

    static QVariant ataAttributes(int reallocatedUnit = 3, qlonglong reallocated = 0)
    {
        return QVariant::fromValue(WireAttributes{
            attribute(5, reallocated, reallocatedUnit), attribute(12, 55, 1),
            attribute(177, 40, 1, 93), attribute(194, 308150, 4),
            attribute(197, 0, 3), attribute(198, 0, 3)});
    }

    static DriveHealth drive(const QString &name, DriveHealth::DriveType type)
    {
        DriveHealth d;
        d.deviceName = name;
        d.devicePath = "/dev/" + name;
        d.instanceId = name + "-first";
        d.driveType = type;
        return d;
    }
    static DriveHealth nvme() { return drive("nvme0n1", DriveHealth::NVMe); }
    static DriveHealth ssd() { return drive("sda", DriveHealth::SATA_SSD); }

    static DriveHealth read(DriveHealth d, int timeoutMs = 2000)
    {
        UDisks2Reader reader(bus(), timeoutMs);
        reader.read(d);
        DiskHealthInfo::deriveHealthVerdict(d);
        return d;
    }

    // What a background refresh reports when nothing could be read.
    static DriveHealth noData()
    {
        DriveHealth d = nvme();
        DiskHealthInfo::deriveHealthVerdict(d);
        return d;
    }

    void writeTool(const QString &name, const QByteArray &body)
    {
        QFile file(mBin.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("#!/bin/sh\n" + body);
        file.close();
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }

    void unlock(DiskHealthInfoLinux &info, const QByteArray &json)
    {
        writeTool("pkexec", "echo '" + json + "'\n");
        info.refreshHealthElevated("/dev/nvme0n1");
    }

    static QByteArray unlockJson()
    {
        return R"({"device":{"type":"nvme"},)"
               R"("nvme_smart_health_information_log":{"percentage_used":50}})";
    }

private slots:
    void initTestCase()
    {
        qDBusRegisterMetaType<WireAttribute>();
        qDBusRegisterMetaType<WireAttributes>();
        qDBusRegisterMetaType<WireInterfaces>();
        qDBusRegisterMetaType<WireObjects>();
        qDBusRegisterMetaType<QList<ushort>>();

        // Unlock is offered only with a smartctl installed; stand one in.
        mSavedPath = qgetenv("PATH");
        writeTool("smartctl", "exit 2\n");
        qputenv("PATH", mBin.path().toLocal8Bit() + ':' + mSavedPath);

        mFake = new FakeUDisks2;
        mFake->moveToThread(&mThread);
        mServer = std::make_unique<QDBusServer>(QStringLiteral("unix:tmpdir=/tmp"));
        QVERIFY2(mServer->isConnected(), "cannot create a private D-Bus socket");
        connect(mServer.get(), &QDBusServer::newConnection, mFake, [this](QDBusConnection peer) {
            peer.registerVirtualObject(QStringLiteral("/"), mFake, QDBusConnection::SubPath);
            mConnected.release();
        });
        mServer->moveToThread(&mThread);
        const QString address = mServer->address();
        mThread.start();
        QVERIFY(QDBusConnection::connectToPeer(address, "fake-udisks2").isConnected());
        QVERIFY(mConnected.tryAcquire(1, 5000));
    }

    void cleanupTestCase()
    {
        QDBusConnection::disconnectFromPeer("fake-udisks2");
        mThread.quit();
        mThread.wait();
        mServer.reset();
        delete mFake;
        qputenv("PATH", mSavedPath);
    }

    void init()
    {
        QMutexLocker locker(&mFake->mutex);
        mFake->objects.clear();
        mFake->attributes.clear();
        mFake->calls.clear();
        mFake->managed = mFake->smart = FakeUDisks2::Reply;
        mFake->objects[QDBusObjectPath(kRoot + "/Manager")][kManager] = {{"Version", "2.10.1"}};
    }

    // Whatever a test does, only these two methods may ever reach UDisks2.
    void cleanup()
    {
        QMutexLocker locker(&mFake->mutex);
        for (const QString &called : std::as_const(mFake->calls)) {
            QVERIFY2(called == "org.freedesktop.DBus.ObjectManager.GetManagedObjects"
                         || called == kAta + ".SmartGetAttributes"
                         || called == kNvme + ".SmartGetAttributes",
                     qPrintable(called));
        }
    }

    void healthyNvme()
    {
        addDisk("nvme0n1", kNvme, nvmeProperties(), nvmeAttributes());
        const DriveHealth d = read(nvme());
        QCOMPARE(d.healthVerdict, "Good");
        QCOMPARE(d.healthPercent, 97);
        QVERIFY(d.smartStatusKnown && d.smartPassed && d.fromUDisks);
        QCOMPARE(d.readTime, qint64(kReadAt));
        QCOMPARE(d.criticalWarning, 0);
        QCOMPARE(d.availableSpare, 100);
        QCOMPARE(d.availableSpareThreshold, 10);
        QCOMPARE(d.percentageUsed, 3);
        QCOMPARE(d.powerCycles, 42);
        QCOMPARE(d.powerOnHours, 1234);
        QCOMPARE(d.unsafeShutdowns, 2);
        QCOMPARE(d.mediaErrors, 0);
        QCOMPARE(d.dataUnitsRead, 2000);
        QCOMPARE(d.dataUnitsWritten, 1000);
        QCOMPARE(d.temperatureCelsius, 39.0);
        QVERIFY(!d.needsElevation && !d.smartctlMissing);
    }

    void warningNvme()
    {
        addDisk("nvme0n1", kNvme, nvmeProperties({"spare", "readonly"}), nvmeAttributes());
        const DriveHealth d = read(nvme());
        QCOMPARE(d.criticalWarning, 0x09);
        QVERIFY(!d.smartPassed);
        QCOMPARE(d.healthVerdict, "Critical");
    }

    void unknownWarningIsStillAWarning()
    {
        addDisk("nvme0n1", kNvme, nvmeProperties({"added_in_a_later_version"}), nvmeAttributes());
        const DriveHealth d = read(nvme());
        QVERIFY(d.criticalWarning > 0);
        QCOMPARE(d.healthVerdict, "Critical");
    }

    void missingTotalsStayUnknown()
    {
        QVariantMap attributes = nvmeAttributes();
        attributes.remove("total_data_read");
        attributes.remove("total_data_written");
        addDisk("nvme0n1", kNvme, nvmeProperties(), attributes);
        const DriveHealth d = read(nvme());
        QVERIFY(d.fromUDisks);
        QCOMPARE(d.dataUnitsRead, -1);
        QCOMPARE(d.dataUnitsWritten, -1);
    }

    void countersAreCappedNotWrapped()
    {
        QVariantMap attributes = nvmeAttributes();
        for (const char *key : {"media_errors", "power_cycles", "unsafe_shutdowns"})
            attributes[key] = wire<qulonglong>(1ULL << 32);
        QVariantMap properties = nvmeProperties();
        properties["SmartPowerOnHours"] = wire<qulonglong>(std::numeric_limits<qulonglong>::max());
        addDisk("nvme0n1", kNvme, properties, attributes);
        const DriveHealth d = read(nvme());
        const int max = std::numeric_limits<int>::max();
        QCOMPARE(d.mediaErrors, max);
        QCOMPARE(d.powerCycles, max);
        QCOMPARE(d.unsafeShutdowns, max);
        QCOMPARE(d.powerOnHours, max);
        QCOMPARE(d.healthVerdict, "Critical");
    }

    void zeroTemperatureAndHoursAreUnknown()
    {
        QVariantMap properties = nvmeProperties();
        properties["SmartTemperature"] = wire<ushort>(0);
        properties["SmartPowerOnHours"] = wire<qulonglong>(0);
        addDisk("nvme0n1", kNvme, properties, nvmeAttributes());
        QVariantMap ata = ataProperties();
        ata["SmartTemperature"] = 0.0;
        ata["SmartPowerOnSeconds"] = wire<qulonglong>(0);
        addDisk("sda", kAta, ata, ataAttributes());
        for (const DriveHealth &d : {read(nvme()), read(ssd())}) {
            QVERIFY(d.fromUDisks);
            QCOMPARE(d.temperatureCelsius, -1.0);
            QCOMPARE(d.powerOnHours, -1);
        }
    }

    void healthySata()
    {
        addDisk("sda", kAta, ataProperties(), ataAttributes());
        const DriveHealth d = read(ssd());
        QCOMPARE(d.healthVerdict, "Good");
        QVERIFY(d.smartStatusKnown && d.smartPassed && d.fromUDisks);
        QCOMPARE(d.wearLevelingCount, 93); // the normalized value
        QCOMPARE(d.healthPercent, 93);
        QCOMPARE(d.reallocatedSectors, 0);
        QCOMPARE(d.pendingSectors, 0);
        QCOMPARE(d.uncorrectableSectors, 0);
        QCOMPARE(d.powerCycles, 55);
        QCOMPARE(d.powerOnHours, 2);
        QCOMPARE(d.temperatureCelsius, 35.0);
        QCOMPARE(d.allAttributes.size(), 6);
        for (const SmartAttribute &a : d.allAttributes)
            QCOMPARE(a.rawValue, -1); // a pretty value is never a raw one
    }

    void failingSata()
    {
        addDisk("sda", kAta, ataProperties(true), ataAttributes());
        const DriveHealth d = read(ssd());
        QVERIFY(!d.smartPassed);
        QCOMPARE(d.healthVerdict, "Critical");
    }

    void unreadableVerdictValueIsNoReading_data()
    {
        QTest::addColumn<bool>("hardDisk");
        QTest::addColumn<int>("id");
        QTest::addColumn<qlonglong>("pretty");
        QTest::addColumn<int>("unit");
        QTest::addColumn<int>("value");
        QTest::addColumn<qlonglong>("badSectors");
        const auto row = [](const char *name, bool hardDisk, int id, qlonglong pretty, int unit,
                            int value, qlonglong badSectors) {
            QTest::newRow(name) << hardDisk << id << pretty << unit << value << badSectors;
        };
        row("5, bad sectors", false, 5, 8, 0, 100, 8);
        row("5, count unknown", false, 5, 8, 0, 100, -1);
        // UDisks2 leaves an attribute it cannot name out of its own total too.
        row("5, no bad sectors", false, 5, 120, 0, 100, 0);
        row("5 on a hard disk", true, 5, 120, 0, 100, 0);
        row("197 on a hard disk", true, 197, 8, 0, 100, 0);
        row("198 on a hard disk", true, 198, 8, 0, 100, 0);
        row("177 without a normalized value", false, 177, 40, 1, -1, 0);
    }

    void unreadableVerdictValueIsNoReading()
    {
        QFETCH(bool, hardDisk);
        QFETCH(int, id);
        QFETCH(qlonglong, pretty);
        QFETCH(int, unit);
        QFETCH(int, value);
        QFETCH(qlonglong, badSectors);
        addDisk("sda", kAta, ataProperties(false, badSectors),
                QVariant::fromValue(WireAttributes{attribute(id, pretty, unit, value)}));
        const DriveHealth d =
            read(drive("sda", hardDisk ? DriveHealth::SATA_HDD : DriveHealth::SATA_SSD));
        QVERIFY(!d.hasSmartData());
        QCOMPARE(d.healthVerdict, "Unknown");
    }

    void unreadableValueTheVerdictIgnoresKeepsTheReading()
    {
        addDisk("sda", kAta, ataProperties(),
                QVariant::fromValue(WireAttributes{attribute(197, 8, 0), attribute(198, 8, 0)}));
        const DriveHealth onSsd = read(ssd());
        QVERIFY(onSsd.fromUDisks);
        QCOMPARE(onSsd.pendingSectors, -1);
        QCOMPARE(onSsd.uncorrectableSectors, -1);

        addDisk("sdb", kAta, ataProperties(),
                QVariant::fromValue(WireAttributes{attribute(177, 40, 1, -1)}));
        QVERIFY(read(drive("sdb", DriveHealth::SATA_HDD)).fromUDisks);
    }

    void neverReadMakesNoAttributeCall()
    {
        QVariantMap properties = nvmeProperties();
        properties["SmartUpdated"] = wire<qulonglong>(0);
        addDisk("nvme0n1", kNvme, properties, nvmeAttributes());
        const DriveHealth d = read(nvme());
        QCOMPARE(d.healthVerdict, "Unknown");
        QVERIFY(!d.fromUDisks);
        QCOMPARE(mFake->calls.size(), 1);
    }

    void failedOrWrongTypeReplyIsUnknown_data()
    {
        QTest::addColumn<bool>("listing");
        QTest::addColumn<int>("mode");
        QTest::newRow("no service") << true << int(FakeUDisks2::Error);
        QTest::newRow("wrong listing type") << true << int(FakeUDisks2::WrongType);
        QTest::newRow("SmartGetAttributes failed") << false << int(FakeUDisks2::Error);
        QTest::newRow("wrong attribute type") << false << int(FakeUDisks2::WrongType);
    }

    void failedOrWrongTypeReplyIsUnknown()
    {
        QFETCH(bool, listing);
        QFETCH(int, mode);
        addDisk("nvme0n1", kNvme, nvmeProperties(), nvmeAttributes());
        addDisk("sda", kAta, ataProperties(), ataAttributes());
        (listing ? mFake->managed : mFake->smart) = FakeUDisks2::Mode(mode);
        for (const DriveHealth &d : {read(nvme()), read(ssd())}) {
            QCOMPARE(d.healthVerdict, "Unknown");
            QVERIFY(!d.hasSmartData());
        }
    }

    void malformedNvmeIsUnknown_data()
    {
        QTest::addColumn<bool>("inProperties");
        QTest::addColumn<QString>("key");
        QTest::addColumn<QVariant>("value"); // invalid: the key is absent
        QTest::newRow("missing media errors") << false << "media_errors" << QVariant();
        QTest::newRow("missing spare") << false << "avail_spare" << QVariant();
        QTest::newRow("media errors as text") << false << "media_errors" << QVariant("0");
        QTest::newRow("spare over 100") << false << "avail_spare" << wire<uchar>(101);
        QTest::newRow("total as int") << false << "total_data_read" << QVariant(1);
        QTest::newRow("no warning list") << true << "SmartCriticalWarning" << QVariant();
        QTest::newRow("warnings as text") << true << "SmartCriticalWarning" << QVariant("");
    }

    void malformedNvmeIsUnknown()
    {
        QFETCH(bool, inProperties);
        QFETCH(QString, key);
        QFETCH(QVariant, value);
        QVariantMap properties = nvmeProperties();
        QVariantMap attributes = nvmeAttributes();
        QVariantMap &target = inProperties ? properties : attributes;
        if (value.isValid())
            target[key] = value;
        else
            target.remove(key);
        addDisk("nvme0n1", kNvme, properties, attributes);
        const DriveHealth d = read(nvme());
        QCOMPARE(d.healthVerdict, "Unknown");
        QVERIFY(!d.hasSmartData());
    }

    void emptyAtaTableIsUnknown()
    {
        addDisk("sda", kAta, ataProperties(), QVariant::fromValue(WireAttributes()));
        QCOMPARE(read(ssd()).healthVerdict, "Unknown");
    }

    void versionWithoutNvmeSupportIsIgnored()
    {
        mFake->objects[QDBusObjectPath(kRoot + "/Manager")][kManager] = {{"Version", "2.9.4"}};
        addDisk("sda", kAta, ataProperties(), ataAttributes());
        QVERIFY(!read(ssd()).fromUDisks);
        QCOMPARE(mFake->calls.size(), 1);
    }

    void noBusMeansNoData()
    {
        UDisks2Reader reader{QDBusConnection(QStringLiteral("never-connected"))};
        DriveHealth d = nvme();
        QVERIFY(!reader.read(d));
    }

    void timeoutStopsFurtherCalls_data()
    {
        QTest::addColumn<bool>("listing");
        QTest::addColumn<int>("expectedCalls");
        QTest::newRow("listing") << true << 1;
        QTest::newRow("attributes") << false << 2;
    }

    void timeoutStopsFurtherCalls()
    {
        QFETCH(bool, listing);
        QFETCH(int, expectedCalls);
        addDisk("nvme0n1", kNvme, nvmeProperties(), nvmeAttributes());
        addDisk("sda", kAta, ataProperties(), ataAttributes());
        (listing ? mFake->managed : mFake->smart) = FakeUDisks2::Silent;

        UDisks2Reader reader(bus(), 100);
        DriveHealth first = nvme(), second = ssd();
        QVERIFY(!reader.read(first));
        QVERIFY(!reader.read(second));
        QVERIFY(!first.hasSmartData() && !second.hasSmartData());
        QCOMPARE(mFake->calls.size(), expectedCalls);
    }

    void oneListingPerRefresh()
    {
        addDisk("nvme0n1", kNvme, nvmeProperties(), nvmeAttributes());
        addDisk("sda", kAta, ataProperties(), ataAttributes());
        UDisks2Reader reader(bus());
        DriveHealth first = nvme(), second = ssd();
        QVERIFY(reader.read(first));
        QVERIFY(reader.read(second));
        QCOMPARE(mFake->calls.size(), 3);
    }

    void smartctlRunsOnlyWithoutAUDisks2Reading()
    {
        const QString marker = mBin.filePath("ran");
        writeTool("smartctl", "echo '{\"device\":{\"type\":\"nvme\"}}'\n: > '"
                                  + marker.toLocal8Bit() + "'\n");
        addDisk("nvme0n1", kNvme, nvmeProperties(), nvmeAttributes());

        UDisks2Reader reader(bus());
        DriveHealth known = nvme();
        DiskHealthInfoLinux::readDriveHealth(known, reader, mBin.filePath("smartctl"));
        QCOMPARE(known.healthVerdict, "Good");
        QVERIFY(!QFile::exists(marker));

        DriveHealth other = drive("nvme1n1", DriveHealth::NVMe);
        DiskHealthInfoLinux::readDriveHealth(other, reader, mBin.filePath("smartctl"));
        QVERIFY(QFile::exists(marker));
        QVERIFY(other.needsElevation); // Unlock is still offered
    }

    void newerReadingWinsAsAWhole()
    {
        DiskHealthInfoLinux info;
        info.setDrives({noData()});
        unlock(info, unlockJson());
        const DriveHealth unlocked = info.getDrives().constFirst();
        QCOMPARE(unlocked.percentageUsed, 50);
        QVERIFY(unlocked.readTime > qint64(kReadAt));

        addDisk("nvme0n1", kNvme, nvmeProperties(), nvmeAttributes());
        info.setDrives({read(nvme())}); // older than the Unlock
        QCOMPARE(info.getDrives().constFirst().percentageUsed, 50);
        QCOMPARE(info.getDrives().constFirst().mediaErrors, -1);

        DriveHealth future = read(nvme());
        future.readTime = QDateTime::currentSecsSinceEpoch() + 3600;
        info.setDrives({future});
        QCOMPARE(info.getDrives().constFirst().percentageUsed, 50);

        QTest::qWait(1100); // times are whole seconds
        DriveHealth newer = read(nvme());
        newer.readTime = QDateTime::currentSecsSinceEpoch();
        info.setDrives({newer});
        QCOMPARE(info.getDrives().constFirst().percentageUsed, 3);
        QCOMPARE(info.getDrives().constFirst().mediaErrors, 0);
    }

    void unlockNewerThanUDisks2ReplacesAllOfIt()
    {
        addDisk("nvme0n1", kNvme, nvmeProperties(), nvmeAttributes());
        DiskHealthInfoLinux info;
        info.setDrives({read(nvme())});
        unlock(info, unlockJson());
        const DriveHealth d = info.getDrives().constFirst();
        QCOMPARE(d.percentageUsed, 50);
        QCOMPARE(d.mediaErrors, -1); // nothing left over from UDisks2
        QVERIFY(!d.fromUDisks);
        info.setDrives({read(nvme())});
        QCOMPARE(info.getDrives().constFirst().percentageUsed, 50);
    }

    void emptyUnlockKeepsTheUDisks2Reading()
    {
        addDisk("nvme0n1", kNvme, nvmeProperties(), nvmeAttributes());
        DiskHealthInfoLinux info;
        info.setDrives({read(nvme())});
        unlock(info, "{}");
        QVERIFY(info.getDrives().constFirst().fromUDisks);
        QCOMPARE(info.getDrives().constFirst().percentageUsed, 3);
    }

    void lastReadingSurvivesARefreshWithoutReply()
    {
        addDisk("nvme0n1", kNvme, nvmeProperties(), nvmeAttributes());
        DiskHealthInfoLinux info;
        info.setDrives({read(nvme())});

        mFake->managed = FakeUDisks2::Silent;
        info.setDrives({read(nvme(), 100)});
        const DriveHealth kept = info.getDrives().constFirst();
        QCOMPARE(kept.healthVerdict, "Good");
        QCOMPARE(kept.readTime, qint64(kReadAt));

        DriveHealth replaced = noData();
        replaced.instanceId = "another drive";
        info.setDrives({replaced});
        QCOMPARE(info.getDrives().constFirst().healthVerdict, "Unknown");
    }

    void smartctlDataReplacesAnEarlierUDisks2Reading()
    {
        addDisk("nvme0n1", kNvme, nvmeProperties(), nvmeAttributes());
        DiskHealthInfoLinux info;
        info.setDrives({read(nvme())});

        mFake->managed = FakeUDisks2::Error;
        writeTool("smartctl", "echo '{\"device\":{\"type\":\"nvme\"},"
                              "\"smart_status\":{\"passed\":false}}'\n");
        UDisks2Reader reader(bus());
        DriveHealth failed = nvme();
        DiskHealthInfoLinux::readDriveHealth(failed, reader, mBin.filePath("smartctl"));
        info.setDrives({failed});
        QCOMPARE(info.getDrives().constFirst().healthVerdict, "Critical");

        info.setDrives({noData()});
        QCOMPARE(info.getDrives().constFirst().healthVerdict, "Critical");
    }
};

QTEST_GUILESS_MAIN(TestUDisks2Reader)
#include "test_udisks2_reader.moc"
