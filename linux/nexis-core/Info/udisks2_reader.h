#ifndef UDISKS2_READER_H
#define UDISKS2_READER_H

#include <Info/disk_health_info.h>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QList>
#include <QMap>
#include <QVariantMap>

// Reads the SMART results UDisks2 has already collected, as an ordinary user
// (GH#649). It calls GetManagedObjects and SmartGetAttributes and nothing else:
// neither does drive I/O nor asks for authorization. One instance per refresh.
class UDisks2Reader
{
public:
    struct AtaAttribute {
        int     id = 0;
        QString name;
        int     value = -1;
        int     worst = -1;
        int     threshold = -1;
        qint64  pretty = 0;
        int     prettyUnit = 0; // 0 unknown, 1 number, 2 ms, 3 sectors, 4 mK
    };
    using Interfaces = QMap<QString, QVariantMap>; // properties by interface
    using Objects = QMap<QString, Interfaces>;     // by object path

    static constexpr int kDefaultTimeoutMs = 2000;

    explicit UDisks2Reader(const QDBusConnection &bus, int timeoutMs = kDefaultTimeoutMs);

    // Fills drive from UDisks2's reading for drive.devicePath. Returns false,
    // leaving drive untouched, if there is no usable reading.
    bool read(DriveHealth &drive);

    // Parsing is separate from the calls. Replies are untrusted: a wrong type,
    // a missing field or an impossible value returns false.
    static bool parseManagedObjects(const QDBusMessage &reply, Objects &objects);
    static bool parseNvmeAttributes(const QDBusMessage &reply, QVariantMap &attributes);
    static bool parseAtaAttributes(const QDBusMessage &reply, QList<AtaAttribute> &attributes);
    static bool applyNvme(const QVariantMap &properties, const QVariantMap &attributes,
                          DriveHealth &drive);
    static bool applyAta(const QVariantMap &properties, const QList<AtaAttribute> &attributes,
                         DriveHealth &drive);

private:
    QDBusMessage call(const QString &path, const QString &interface, const QString &method,
                      const QVariantList &arguments = {});
    void loadObjects();

    QDBusConnection mBus;
    int     mTimeoutMs;
    bool    mLoaded = false;
    bool    mTimedOut = false;
    Objects mObjects;
};

#endif // UDISKS2_READER_H
