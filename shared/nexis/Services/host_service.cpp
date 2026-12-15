#include "host_service.h"
#include <QRegularExpression>
#include <QHostAddress>
#include <QDebug>
#include <Utils/file_util.h>
#include <Utils/command_util.h>

HostService *HostService::instance = nullptr;

HostService *HostService::ins()
{
    if (!instance)
        instance = new HostService;
    return instance;
}

HostService::HostService(QObject *parent)
    : QObject(parent)
{
}

QStringList HostService::readHostFile()
{
    return FileUtil::readListFromFile("/etc/hosts");
}

QMap<int, HostEntry> HostService::parseHostEntries(const QStringList &fileContent)
{
    QMap<int, HostEntry> entries;

    int i = 0;
    for (const QString &line : fileContent)
    {
        if (!line.trimmed().startsWith("#") && !line.trimmed().isEmpty())
        {
            QString effective = line.trimmed();
            int commentIdx = effective.indexOf('#');
            if (commentIdx >= 0)
                effective.truncate(commentIdx);
            effective = effective.trimmed();
            if (effective.isEmpty()) { i++; continue; }

            static const QRegularExpression whitespace("\\s+");
            QStringList lineItems = effective.split(whitespace);

            if (lineItems.count() > 1) {
                HostEntry entry;
                entry.ip = lineItems.at(0).trimmed();
                entry.fullQualified = lineItems.at(1).trimmed();
                entry.aliases = lineItems.count() > 2 ? lineItems.mid(2).join(" ") : "";

                entries.insert(i, entry);
            }
        }
        i++;
    }

    return entries;
}

bool HostService::isValidIP(const QString &ip)
{
    QHostAddress addr;
    return addr.setAddress(ip);
}

bool HostService::isValidHostname(const QString &hostname)
{
    if (hostname.isEmpty() || hostname.length() > 253)
        return false;

    static const QRegularExpression labelRegex("^[a-zA-Z0-9]([a-zA-Z0-9_-]{0,61}[a-zA-Z0-9])?$");

    QStringList labels = hostname.split('.');
    for (const QString &label : labels) {
        if (label.isEmpty() || label.length() > 63)
            return false;
        if (label.length() == 1) {
            if (!label.at(0).isLetterOrNumber())
                return false;
        } else if (!labelRegex.match(label).hasMatch()) {
            return false;
        }
    }
    return true;
}

bool HostService::createBackup()
{
    const ExecResult result = CommandUtil::sudoExecWithStatus("cp", {"-p", "/etc/hosts", "/etc/hosts.nexis-backup"});
    if (!result.ok()) {
        qWarning() << "Backup failed:" << result.error;
        emit backupFailed(result.error);
        return false;
    }
    return true;
}

HostService::SaveOutcome HostService::saveHostFileWithBackup(const QStringList &content)
{
    // The content travels on stdin and is never part of the command line.
    // Both paths are fixed literals. The backup runs first; if it fails the
    // script exits before `tee` so /etc/hosts is left untouched.
    const QString script = QStringLiteral(
        "cp -p /etc/hosts /etc/hosts.nexis-backup || "
        "{ echo %1 >&2; exit %2; } ; tee /etc/hosts >/dev/null")
        .arg(QString::fromLatin1(backupFailedMarker()))
        .arg(kBackupFailedExitCode);

    const QString data = content.join("\n") + "\n";
    const ExecResult result = CommandUtil::sudoExecWithStatus("sh", {"-c", script}, data.toUtf8());

    if (result.ok()) {
        emit saveSucceeded();
        return SaveOutcome::Saved;
    }

    if (result.exitCode == kBackupFailedExitCode
        || result.error.contains(QString::fromLatin1(backupFailedMarker()))) {
        qWarning() << "Backup failed:" << result.error;
        emit backupFailed(result.error);
        return SaveOutcome::BackupFailed;
    }

    qCritical() << "Save failed:" << result.error;
    emit saveFailed(result.error.isEmpty()
        ? QObject::tr("The operation was cancelled or permission was denied.")
        : result.error);
    return SaveOutcome::Failed;
}

bool HostService::saveHostFile(const QStringList &content)
{
    QString data = content.join("\n") + "\n";
    const ExecResult result = CommandUtil::sudoExecWithStatus("tee", {"/etc/hosts"}, data.toUtf8());

    if (!result.ok()) {
        qCritical() << "Save failed:" << result.error;
        emit saveFailed(result.error.isEmpty()
            ? QObject::tr("The operation was cancelled or permission was denied.")
            : result.error);
        return false;
    }

    emit saveSucceeded();
    return true;
}
