#include "udisks2_reader.h"

#include <QDBusArgument>
#include <QDBusError>
#include <QDBusObjectPath>
#include <QFile>
#include <QVersionNumber>

#include <limits>

namespace {
const QString kService = QStringLiteral("org.freedesktop.UDisks2");
const QString kRootPath = QStringLiteral("/org/freedesktop/UDisks2");
const QString kObjectManager = QStringLiteral("org.freedesktop.DBus.ObjectManager");
const QString kManager = QStringLiteral("org.freedesktop.UDisks2.Manager");
const QString kBlock = QStringLiteral("org.freedesktop.UDisks2.Block");
const QString kAta = QStringLiteral("org.freedesktop.UDisks2.Drive.Ata");
const QString kNvme = QStringLiteral("org.freedesktop.UDisks2.NVMe.Controller");

// True only if the entry is present with exactly the D-Bus type UDisks2 declares.
template <typename T>
bool take(const QVariantMap &map, const char *key, T &out)
{
    const QVariant value = map.value(QLatin1String(key));
    if (value.metaType() != QMetaType::fromType<T>())
        return false;
    out = value.value<T>();
    return true;
}

// DriveHealth counters are int; a 64-bit value must never wrap.
int capped(quint64 value)
{
    return static_cast<int>(qMin<quint64>(value, std::numeric_limits<int>::max()));
}

void setTemperature(DriveHealth &drive, double celsius)
{
    if (celsius > -273 && celsius < 200)
        drive.temperatureCelsius = celsius;
}

bool isReply(const QDBusMessage &reply, const char *signature)
{
    return reply.type() == QDBusMessage::ReplyMessage
        && reply.signature() == QLatin1String(signature)
        && reply.arguments().size() == 1;
}
} // namespace

UDisks2Reader::UDisks2Reader(const QDBusConnection &bus, int timeoutMs)
    : mBus(bus), mTimeoutMs(timeoutMs)
{
}

QDBusMessage UDisks2Reader::call(const QString &path, const QString &interface,
                                 const QString &method, const QVariantList &arguments)
{
    // After one timeout, ask nothing else of an unresponsive daemon this refresh.
    if (mTimedOut || !mBus.isConnected())
        return QDBusMessage();

    QDBusMessage message = QDBusMessage::createMethodCall(kService, path, interface, method);
    message.setArguments(arguments);
    const QDBusMessage reply = mBus.call(message, QDBus::Block, mTimeoutMs);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        for (QDBusError::ErrorType type : {QDBusError::NoReply, QDBusError::Timeout, QDBusError::TimedOut}) {
            if (reply.errorName() == QDBusError::errorString(type))
                mTimedOut = true;
        }
    }
    return reply;
}

void UDisks2Reader::loadObjects()
{
    mLoaded = true;
    Objects objects;
    if (!parseManagedObjects(call(kRootPath, kObjectManager, QStringLiteral("GetManagedObjects")),
                             objects))
        return;

    // Versions before 2.10 have no NVMe support; leave them alone entirely.
    QString version;
    take(objects.value(kRootPath + QStringLiteral("/Manager")).value(kManager), "Version", version);
    if (QVersionNumber::fromString(version) >= QVersionNumber(2, 10))
        mObjects = objects;
}

bool UDisks2Reader::read(DriveHealth &drive)
{
    if (!mLoaded)
        loadObjects();

    QString drivePath;
    const QByteArray devicePath = QFile::encodeName(drive.devicePath);
    for (const Interfaces &interfaces : std::as_const(mObjects)) {
        const QVariantMap block = interfaces.value(kBlock);
        QByteArray device; // NUL-terminated on the wire
        QDBusObjectPath link;
        if (take(block, "Device", device) && devicePath == device.constData()
            && take(block, "Drive", link)) {
            drivePath = link.path();
            break;
        }
    }

    const bool nvme = drive.driveType == DriveHealth::NVMe;
    const QString &interface = nvme ? kNvme : kAta;
    const QVariantMap properties = mObjects.value(drivePath).value(interface);
    qulonglong updated = 0; // 0: nothing collected, the other values are meaningless
    if (!take(properties, "SmartUpdated", updated) || updated == 0)
        return false;

    const QDBusMessage reply = call(drivePath, interface, QStringLiteral("SmartGetAttributes"),
                                    {QVariantMap()});
    DriveHealth reading = drive;
    if (nvme) {
        QVariantMap attributes;
        if (!parseNvmeAttributes(reply, attributes) || !applyNvme(properties, attributes, reading))
            return false;
    } else {
        QList<AtaAttribute> attributes;
        if (!parseAtaAttributes(reply, attributes) || !applyAta(properties, attributes, reading))
            return false;
    }
    reading.readTime = static_cast<qint64>(
        qMin<quint64>(updated, std::numeric_limits<qint64>::max()));
    reading.fromUDisks = true;
    drive = reading;
    return true;
}

bool UDisks2Reader::parseManagedObjects(const QDBusMessage &reply, Objects &objects)
{
    if (!isReply(reply, "a{oa{sa{sv}}}"))
        return false;

    const QDBusArgument argument = reply.arguments().constFirst().value<QDBusArgument>();
    argument.beginMap();
    while (!argument.atEnd()) {
        QDBusObjectPath path;
        Interfaces interfaces;
        argument.beginMapEntry();
        argument >> path >> interfaces;
        argument.endMapEntry();
        objects.insert(path.path(), interfaces);
    }
    argument.endMap();
    return true;
}

bool UDisks2Reader::parseNvmeAttributes(const QDBusMessage &reply, QVariantMap &attributes)
{
    if (!isReply(reply, "a{sv}"))
        return false;
    attributes = qdbus_cast<QVariantMap>(reply.arguments().constFirst());
    return true;
}

bool UDisks2Reader::parseAtaAttributes(const QDBusMessage &reply, QList<AtaAttribute> &attributes)
{
    if (!isReply(reply, "a(ysqiiixia{sv})"))
        return false;

    const QDBusArgument argument = reply.arguments().constFirst().value<QDBusArgument>();
    argument.beginArray();
    while (!argument.atEnd()) {
        uchar id = 0;
        ushort flags = 0;
        qlonglong pretty = 0;
        QVariantMap expansion;
        AtaAttribute attribute;
        argument.beginStructure();
        argument >> id >> attribute.name >> flags >> attribute.value >> attribute.worst
                 >> attribute.threshold >> pretty >> attribute.prettyUnit >> expansion;
        argument.endStructure();
        attribute.id = id;
        attribute.pretty = pretty;
        attributes.append(attribute);
    }
    argument.endArray();
    return true;
}

bool UDisks2Reader::applyNvme(const QVariantMap &properties, const QVariantMap &attributes,
                              DriveHealth &drive)
{
    DriveHealth reading = drive;

    uchar spare = 0, spareThreshold = 0, used = 0;
    qulonglong cycles = 0, unsafeShutdowns = 0, mediaErrors = 0, hours = 0;
    ushort kelvin = 0;
    QStringList warnings;
    if (!take(attributes, "avail_spare", spare) || !take(attributes, "spare_thresh", spareThreshold)
        || !take(attributes, "percent_used", used) || !take(attributes, "power_cycles", cycles)
        || !take(attributes, "unsafe_shutdowns", unsafeShutdowns)
        || !take(attributes, "media_errors", mediaErrors)
        || !take(properties, "SmartCriticalWarning", warnings)
        || !take(properties, "SmartPowerOnHours", hours)
        || !take(properties, "SmartTemperature", kelvin)
        || spare > 100 || spareThreshold > 100)
        return false;

    reading.availableSpare = spare;
    reading.availableSpareThreshold = spareThreshold;
    reading.percentageUsed = used;
    reading.powerCycles = capped(cycles);
    reading.unsafeShutdowns = capped(unsafeShutdowns);
    reading.mediaErrors = capped(mediaErrors);

    // Byte totals are left out when zero; a missing one stays unknown.
    const auto takeTotal = [&attributes](const char *key, qint64 &dataUnits) {
        if (!attributes.contains(QLatin1String(key)))
            return true;
        qulonglong bytes = 0;
        if (!take(attributes, key, bytes))
            return false;
        dataUnits = static_cast<qint64>(bytes / 512000);
        return true;
    };
    if (!takeTotal("total_data_read", reading.dataUnitsRead)
        || !takeTotal("total_data_written", reading.dataUnitsWritten))
        return false;

    // NVMe critical warning bits, in the order of the specification.
    static const QStringList kWarningBits = {
        QStringLiteral("spare"), QStringLiteral("temperature"), QStringLiteral("degraded"),
        QStringLiteral("readonly"), QStringLiteral("volatile_mem"), QStringLiteral("pmr_readonly")};
    int mask = 0;
    for (const QString &warning : std::as_const(warnings)) {
        const int bit = kWarningBits.indexOf(warning);
        mask |= 1 << (bit < 0 ? 7 : bit); // an unknown warning is still a warning
    }
    reading.criticalWarning = mask;
    reading.smartPassed = mask == 0; // as smartctl reports NVMe
    reading.smartStatusKnown = true;

    if (hours > 0)
        reading.powerOnHours = capped(hours);
    if (kelvin > 0)
        setTemperature(reading, kelvin - 273); // whole degrees, as smartctl

    drive = reading;
    return true;
}

bool UDisks2Reader::applyAta(const QVariantMap &properties, const QList<AtaAttribute> &attributes,
                             DriveHealth &drive)
{
    DriveHealth reading = drive;

    bool failing = false;
    double kelvin = 0;
    qulonglong seconds = 0;
    if (!take(properties, "SmartFailing", failing) || !take(properties, "SmartTemperature", kelvin)
        || !take(properties, "SmartPowerOnSeconds", seconds) || attributes.isEmpty())
        return false;

    const bool hardDisk = drive.driveType == DriveHealth::SATA_HDD;
    for (const AtaAttribute &attribute : attributes) {
        const bool isCount = attribute.prettyUnit == 1 || attribute.prettyUnit == 3;
        if (attribute.value < -1 || attribute.value > 255 || (isCount && attribute.pretty < 0))
            return false;
        const int count = isCount ? capped(static_cast<quint64>(attribute.pretty)) : -1;

        // A value the verdict uses but cannot read could pass as Good. UDisks2's
        // bad-sector total skips attributes it cannot name, so 0 proves nothing.
        const bool verdictCount = attribute.id == 5
            || (hardDisk && (attribute.id == 197 || attribute.id == 198));
        if ((verdictCount && !isCount)
            || (!hardDisk && attribute.id == 177 && attribute.value < 0))
            return false;

        switch (attribute.id) {
        case 5:   reading.reallocatedSectors = count; break;
        case 12:  reading.powerCycles = count; break;
        case 177: reading.wearLevelingCount = attribute.value; break;
        case 196: reading.reallocatedEvents = count; break;
        case 197: reading.pendingSectors = count; break;
        case 198: reading.uncorrectableSectors = count; break;
        default: break;
        }

        // The pretty value is not the raw one, so rawValue stays unknown.
        SmartAttribute entry;
        entry.id = attribute.id;
        entry.name = attribute.name;
        entry.value = attribute.value;
        entry.worst = attribute.worst;
        entry.threshold = attribute.threshold;
        reading.allAttributes.append(entry);
    }

    reading.smartPassed = !failing;
    reading.smartStatusKnown = true;
    if (seconds > 0)
        reading.powerOnHours = capped(seconds / 3600);
    if (kelvin > 0)
        setTemperature(reading, kelvin - 273.15);

    drive = reading;
    return true;
}
