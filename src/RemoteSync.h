#pragma once

#include "Types.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QString>

class QThread;
class QTimer;

// Remote server (MariaDB / MySQL, e.g. on a Synology NAS): central journal of the QSOs of every
// station. The local SQLite database stays the log of this PC (logging never waits for the
// network); the server is used to share and catch up:
//
//   * every QSO logged / edited / deleted here is sent at once (if the server is reachable);
//   * every 5 s the changes made by the other stations are read ("rev" counter of the server);
//   * when the connection is (re)established, and every minute, the two logs are compared and
//     each side gets what it is missing (QSOs logged while the server was unreachable…).
//
// One table on the server, created automatically:
//   qtlf_qso (uuid PK, contest_key, rev, updated, deleted, node, payload JSON)
// + qtlf_rev (one counter row): every write gets the next "rev", read with "rev > last".
// The newest change of a QSO wins (same rule as the network between stations).
struct ServerConfig
{
    bool enabled = false;
    QString host;
    int port = 3306;
    QString database = "qtlf";
    QString user;
    QString password;           // stored in qTLF.ini (plain text)
    static ServerConfig load();
    void save() const;
    static bool driverAvailable();
    static QString driverHelp();
    // synchronous test (dialog): connects, creates the tables if needed. Returns "" if OK.
    static QString test(const ServerConfig &cfg);
};

class RemoteSyncWorker;

class RemoteSync : public QObject
{
    Q_OBJECT
public:
    explicit RemoteSync(QObject *parent = nullptr);
    ~RemoteSync() override;

    enum class State { Off, Connecting, Online, Offline };

    void start(const ServerConfig &cfg, const QString &contestKey);
    void stop();
    State state() const { return m_state; }
    QString lastError() const { return m_error; }
    QString serverName() const { return m_cfg.host; }

    // local log, given by the main window for the comparisons (QSOs + deletions)
    void setLocalLog(const QVector<Qso> &qsos, const QHash<QString, qint64> &tombstones);
    void pushQso(const Qso &q);
    void pushDelete(const QString &uuid, qint64 updated);

signals:
    void qsoReceived(const Qso &q);
    void deleteReceived(const QString &uuid, qint64 updated);
    void stateChanged();

private:
    void setState(State s, const QString &error = QString());
    void reconcile(bool pullAll);
    QJsonArray localStates() const;

    ServerConfig m_cfg;
    QString m_key;
    State m_state = State::Off;
    QString m_error;
    QThread *m_thread = nullptr;
    RemoteSyncWorker *m_worker = nullptr;
    QTimer *m_pullTimer = nullptr;
    QTimer *m_reconcileTimer = nullptr;
    QTimer *m_retryTimer = nullptr;
    qint64 m_lastRev = 0;
    bool m_busyPull = false;
    QVector<Qso> m_qsos;
    QHash<QString, qint64> m_tombstones;
};
