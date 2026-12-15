#ifndef HOST_SERVICE_H
#define HOST_SERVICE_H

#include <QObject>
#include <QMap>

struct HostEntry {
    QString ip;
    QString fullQualified;
    QString aliases;
};

class HostService : public QObject
{
    Q_OBJECT

public:
    static HostService *ins();

    QStringList readHostFile();
    static QMap<int, HostEntry> parseHostEntries(const QStringList &fileContent);

    static bool isValidIP(const QString &ip);
    static bool isValidHostname(const QString &hostname);

    // Write /etc/hosts only (no backup). One elevated call.
    bool saveHostFile(const QStringList &content);
    bool createBackup();

    // SSO-29427: backup + write in ONE elevated call (one password prompt).
    enum class SaveOutcome {
        Saved,          // backup taken and /etc/hosts written
        BackupFailed,   // backup step failed, /etc/hosts NOT touched
        Failed          // elevation refused/cancelled or the write failed
    };
    SaveOutcome saveHostFileWithBackup(const QStringList &content);

    // Exit status the combined script uses for "backup failed, nothing
    // written". Chosen outside pkexec's own 126/127 so it is unambiguous.
    static constexpr int kBackupFailedExitCode = 73;
    // Also written to stderr: osascript folds a failing script's exit status
    // into its own, so on macOS this marker is how the outcome is recognised.
    static const char *backupFailedMarker() { return "NEXIS_HOSTS_BACKUP_FAILED"; }

signals:
    void saveSucceeded();
    void saveFailed(QString errorMessage);
    void backupFailed(QString errorMessage);

private:
    explicit HostService(QObject *parent = nullptr);
    static HostService *instance;
};

#endif // HOST_SERVICE_H
