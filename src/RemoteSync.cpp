#include "RemoteSync.h"

#include "Lan.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QThread>
#include <QTimer>
#include <QUuid>

namespace {
constexpr int PullMs = 5000;            // changes of the other stations
constexpr int ReconcileMs = 60000;      // full comparison of the two logs
constexpr int RetryMs = 15000;          // server unreachable: new attempt

const char *kSchema[] = {
    "CREATE TABLE IF NOT EXISTS qtlf_qso ("
    " uuid VARCHAR(40) NOT NULL PRIMARY KEY,"
    " contest_key VARCHAR(200) NOT NULL,"
    " rev BIGINT NOT NULL,"
    " updated BIGINT NOT NULL,"
    " deleted TINYINT NOT NULL DEFAULT 0,"
    " node VARCHAR(40),"
    " payload TEXT,"
    " KEY k_contest_rev (contest_key, rev)"
    ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4",
    "CREATE TABLE IF NOT EXISTS qtlf_rev (id INT NOT NULL PRIMARY KEY, rev BIGINT NOT NULL) ENGINE=InnoDB",
    "INSERT IGNORE INTO qtlf_rev (id, rev) VALUES (1, 0)",
};

QSqlDatabase makeConnection(const ServerConfig &cfg, const QString &name)
{
    QSqlDatabase db = QSqlDatabase::addDatabase("QMYSQL", name);
    db.setHostName(cfg.host);
    db.setPort(cfg.port);
    db.setDatabaseName(cfg.database);
    db.setUserName(cfg.user);
    db.setPassword(cfg.password);
    // short time-outs: a NAS that does not answer must not keep qTLF waiting
    db.setConnectOptions("MYSQL_OPT_CONNECT_TIMEOUT=5;MYSQL_OPT_READ_TIMEOUT=10;MYSQL_OPT_WRITE_TIMEOUT=10");
    return db;
}

QString openAndPrepare(QSqlDatabase &db)
{
    if (!db.open())
        return db.lastError().text();
    QSqlQuery q(db);
    for (const char *s : kSchema)
        if (!q.exec(QString::fromLatin1(s)))
            return q.lastError().text();
    return QString();
}
}   // namespace

// ===================================================================== ServerConfig

ServerConfig ServerConfig::load()
{
    ServerConfig c;
    QSettings s;
    s.beginGroup("server");
    c.enabled = s.value("enabled", false).toBool();
    c.host = s.value("host").toString().trimmed();
    c.port = qBound(1, s.value("port", c.port).toInt(), 65535);
    c.database = s.value("database", c.database).toString().trimmed();
    c.user = s.value("user").toString().trimmed();
    c.password = s.value("password").toString();
    s.endGroup();
    return c;
}

void ServerConfig::save() const
{
    QSettings s;
    s.beginGroup("server");
    s.setValue("enabled", enabled);
    s.setValue("host", host);
    s.setValue("port", port);
    s.setValue("database", database);
    s.setValue("user", user);
    s.setValue("password", password);
    s.endGroup();
}

bool ServerConfig::driverAvailable()
{
    return QSqlDatabase::isDriverAvailable("QMYSQL");
}

QString ServerConfig::driverHelp()
{
#ifdef Q_OS_WIN
    return QObject::tr("The MariaDB / MySQL driver of Qt is missing: sqldrivers\\qsqlmysql.dll and "
                       "libmariadb.dll must be next to qtlf.exe (see docs/BUILD-WINDOWS.md).");
#else
    return QObject::tr("The MariaDB / MySQL driver of Qt is missing. Debian / Ubuntu: sudo apt install "
                       "libqt6sql6-mysql — Fedora: qt6-qtbase-mysql — openSUSE: qt6-sql-mysql.");
#endif
}

QString ServerConfig::test(const ServerConfig &cfg)
{
    if (!driverAvailable())
        return driverHelp();
    if (cfg.host.isEmpty() || cfg.database.isEmpty() || cfg.user.isEmpty())
        return QObject::tr("Server, database and user are needed.");
    const QString name = "qtlf_test_" + QUuid::createUuid().toString(QUuid::WithoutBraces);
    QString err;
    {
        QSqlDatabase db = makeConnection(cfg, name);
        err = openAndPrepare(db);
        if (err.isEmpty()) {
            QSqlQuery q(db);
            q.exec("SELECT COUNT(*), COUNT(DISTINCT contest_key) FROM qtlf_qso");
            if (q.next())
                err.clear();
        }
        db.close();
    }
    QSqlDatabase::removeDatabase(name);
    return err;
}

// ===================================================================== worker (own thread)

class RemoteSyncWorker : public QObject
{
    Q_OBJECT
public:
    ~RemoteSyncWorker() override { close(); }

    void open(const ServerConfig &cfg)
    {
        close();
        m_name = "qtlf_sync_" + QUuid::createUuid().toString(QUuid::WithoutBraces);
        QString err;
        {
            QSqlDatabase db = makeConnection(cfg, m_name);
            err = openAndPrepare(db);
        }
        if (!err.isEmpty())
            close();
        emit opened(err);
    }

    // pushes the local states newer than the server's, then reads the changes since 'sinceRev'
    void reconcile(const QString &key, const QJsonArray &local, qint64 sinceRev)
    {
        QSqlDatabase db = QSqlDatabase::database(m_name, false);
        if (!db.isOpen()) { emit reconciled(QJsonArray(), sinceRev, 0, tr("not connected")); return; }
        QHash<QString, qint64> server;
        QSqlQuery q(db);
        q.prepare("SELECT uuid, updated FROM qtlf_qso WHERE contest_key = ?");
        q.addBindValue(key);
        if (!q.exec()) { fail(q); emit reconciled(QJsonArray(), sinceRev, 0, m_error); return; }
        while (q.next())
            server.insert(q.value(0).toString(), q.value(1).toLongLong());
        int pushed = 0;
        for (const QJsonValue &v : local) {
            const QJsonObject o = v.toObject();
            const QString uuid = o["u"].toString();
            const qint64 up = o["up"].toVariant().toLongLong();
            if (server.contains(uuid) && server.value(uuid) >= up)
                continue;
            const QString err = upsert(db, key, o);
            if (!err.isEmpty()) { emit reconciled(QJsonArray(), sinceRev, pushed, err); return; }
            ++pushed;
        }
        qint64 rev = sinceRev;
        QJsonArray changes;
        const QString err = readSince(db, key, sinceRev, changes, rev);
        emit reconciled(changes, rev, pushed, err);
    }

    void push(const QString &key, const QJsonObject &state)
    {
        QSqlDatabase db = QSqlDatabase::database(m_name, false);
        emit pushed(db.isOpen() ? upsert(db, key, state) : tr("not connected"));
    }

    void pull(const QString &key, qint64 sinceRev)
    {
        QSqlDatabase db = QSqlDatabase::database(m_name, false);
        if (!db.isOpen()) { emit pulled(QJsonArray(), sinceRev, tr("not connected")); return; }
        qint64 rev = sinceRev;
        QJsonArray changes;
        const QString err = readSince(db, key, sinceRev, changes, rev);
        emit pulled(changes, rev, err);
    }

    void close()
    {
        if (m_name.isEmpty())
            return;
        {
            QSqlDatabase db = QSqlDatabase::database(m_name, false);
            if (db.isValid())
                db.close();
        }
        QSqlDatabase::removeDatabase(m_name);
        m_name.clear();
    }

signals:
    void opened(const QString &error);
    void reconciled(const QJsonArray &changes, qint64 rev, int pushed, const QString &error);
    void pushed(const QString &error);
    void pulled(const QJsonArray &changes, qint64 rev, const QString &error);

private:
    QString fail(const QSqlQuery &q)
    {
        m_error = q.lastError().text();
        return m_error;
    }

    // one QSO state (or deletion) into the server, if newer than the server's copy
    QString upsert(QSqlDatabase &db, const QString &key, const QJsonObject &o)
    {
        const QString uuid = o["u"].toString();
        const qint64 up = o["up"].toVariant().toLongLong();
        const bool deleted = o["del"].toInt() != 0;
        if (uuid.isEmpty())
            return QString();
        if (!db.transaction())
            return db.lastError().text();
        QSqlQuery q(db);
        auto abort = [&](const QSqlQuery &failed) {
            const QString e = failed.lastError().text();
            db.rollback();
            return e;
        };
        q.prepare("SELECT updated FROM qtlf_qso WHERE uuid = ? FOR UPDATE");
        q.addBindValue(uuid);
        if (!q.exec()) return abort(q);
        if (q.next() && q.value(0).toLongLong() >= up) {
            db.rollback();                      // the server has this change or a newer one
            return QString();
        }
        // next revision (the counter row stays locked until the commit: revisions are committed
        // in order, a reader never skips one)
        if (!q.exec("UPDATE qtlf_rev SET rev = LAST_INSERT_ID(rev + 1) WHERE id = 1")) return abort(q);
        if (!q.exec("SELECT LAST_INSERT_ID()") || !q.next()) return abort(q);
        const qint64 rev = q.value(0).toLongLong();
        q.prepare("INSERT INTO qtlf_qso (uuid, contest_key, rev, updated, deleted, node, payload) "
                  "VALUES (?, ?, ?, ?, ?, ?, ?) ON DUPLICATE KEY UPDATE contest_key = VALUES(contest_key), "
                  "rev = VALUES(rev), updated = VALUES(updated), deleted = VALUES(deleted), "
                  "node = VALUES(node), payload = VALUES(payload)");
        q.addBindValue(uuid);
        q.addBindValue(key);
        q.addBindValue(rev);
        q.addBindValue(up);
        q.addBindValue(deleted ? 1 : 0);
        q.addBindValue(o["o"].toString());
        q.addBindValue(deleted ? QString() : QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));
        if (!q.exec()) return abort(q);
        if (!db.commit())
            return db.lastError().text();
        return QString();
    }

    QString readSince(QSqlDatabase &db, const QString &key, qint64 since, QJsonArray &out, qint64 &rev)
    {
        QSqlQuery q(db);
        q.prepare("SELECT rev, uuid, updated, deleted, payload FROM qtlf_qso "
                  "WHERE contest_key = ? AND rev > ? ORDER BY rev LIMIT 5000");
        q.addBindValue(key);
        q.addBindValue(since);
        if (!q.exec())
            return fail(q);
        while (q.next()) {
            rev = qMax(rev, q.value(0).toLongLong());
            if (q.value(3).toInt() != 0) {
                out << QJsonObject{{"u", q.value(1).toString()}, {"up", q.value(2).toLongLong()}, {"del", 1}};
            } else {
                QJsonObject o = QJsonDocument::fromJson(q.value(4).toString().toUtf8()).object();
                if (!o.isEmpty())
                    out << o;
            }
        }
        return QString();
    }

    QString m_name;
    QString m_error;
};

// ===================================================================== RemoteSync (GUI thread)

RemoteSync::RemoteSync(QObject *parent) : QObject(parent)
{
}

RemoteSync::~RemoteSync()
{
    blockSignals(true);
    stop();
}

void RemoteSync::setState(State s, const QString &error)
{
    m_state = s;
    m_error = error;
    emit stateChanged();
}

void RemoteSync::start(const ServerConfig &cfg, const QString &contestKey)
{
    stop();
    m_cfg = cfg;
    m_key = contestKey;
    m_lastRev = 0;
    if (!cfg.enabled)
        return;
    if (!ServerConfig::driverAvailable()) {
        setState(State::Offline, ServerConfig::driverHelp());
        return;
    }
    m_thread = new QThread(this);
    m_worker = new RemoteSyncWorker;
    m_worker->moveToThread(m_thread);
    connect(m_thread, &QThread::finished, m_worker, &QObject::deleteLater);

    connect(m_worker, &RemoteSyncWorker::opened, this, [this](const QString &err) {
        if (!err.isEmpty()) {
            setState(State::Offline, err);
            m_retryTimer->start(RetryMs);
            return;
        }
        setState(State::Online);
        reconcile(true);                        // everything, the first time
        m_pullTimer->start(PullMs);
        m_reconcileTimer->start(ReconcileMs);
    });
    auto received = [this](const QJsonArray &changes) {
        for (const QJsonValue &v : changes) {
            const QJsonObject o = v.toObject();
            if (o["del"].toInt())
                emit deleteReceived(o["u"].toString(), o["up"].toVariant().toLongLong());
            else
                emit qsoReceived(Lan::qsoFromJson(o));
        }
    };
    auto lost = [this](const QString &err) {
        m_pullTimer->stop();
        m_reconcileTimer->stop();
        setState(State::Offline, err);
        m_retryTimer->start(RetryMs);
    };
    connect(m_worker, &RemoteSyncWorker::reconciled, this,
            [this, received, lost](const QJsonArray &changes, qint64 rev, int, const QString &err) {
        m_busyPull = false;
        received(changes);
        m_lastRev = qMax(m_lastRev, rev);
        if (!err.isEmpty())
            lost(err);
        else if (m_state != State::Online)
            setState(State::Online);
    });
    connect(m_worker, &RemoteSyncWorker::pulled, this,
            [this, received, lost](const QJsonArray &changes, qint64 rev, const QString &err) {
        m_busyPull = false;
        received(changes);
        m_lastRev = qMax(m_lastRev, rev);
        if (!err.isEmpty())
            lost(err);
    });
    connect(m_worker, &RemoteSyncWorker::pushed, this, [lost](const QString &err) {
        if (!err.isEmpty())
            lost(err);                          // the change is sent again by the next comparison
    });

    m_pullTimer = new QTimer(this);
    connect(m_pullTimer, &QTimer::timeout, this, [this] {
        if (m_busyPull || m_state != State::Online)
            return;
        m_busyPull = true;
        const QString key = m_key;
        const qint64 since = m_lastRev;
        QMetaObject::invokeMethod(m_worker, [w = m_worker, key, since] { w->pull(key, since); });
    });
    m_reconcileTimer = new QTimer(this);
    connect(m_reconcileTimer, &QTimer::timeout, this, [this] { reconcile(false); });
    m_retryTimer = new QTimer(this);
    m_retryTimer->setSingleShot(true);
    connect(m_retryTimer, &QTimer::timeout, this, [this] {
        setState(State::Connecting, m_error);
        const ServerConfig c = m_cfg;
        QMetaObject::invokeMethod(m_worker, [w = m_worker, c] { w->open(c); });
    });

    m_thread->start();
    setState(State::Connecting);
    const ServerConfig c = m_cfg;
    QMetaObject::invokeMethod(m_worker, [w = m_worker, c] { w->open(c); });
}

void RemoteSync::stop()
{
    delete m_pullTimer;
    m_pullTimer = nullptr;
    delete m_reconcileTimer;
    m_reconcileTimer = nullptr;
    delete m_retryTimer;
    m_retryTimer = nullptr;
    if (m_thread) {
        // the worker closes its connection in its own thread, then is deleted (finished)
        QMetaObject::invokeMethod(m_worker, [w = m_worker] { w->close(); }, Qt::BlockingQueuedConnection);
        m_thread->quit();
        m_thread->wait(15000);
        delete m_thread;
        m_thread = nullptr;
        m_worker = nullptr;
    }
    m_busyPull = false;
    if (m_state != State::Off)
        setState(State::Off);
}

void RemoteSync::setLocalLog(const QVector<Qso> &qsos, const QHash<QString, qint64> &tombstones)
{
    m_qsos = qsos;
    m_tombstones = tombstones;
}

QJsonArray RemoteSync::localStates() const
{
    QJsonArray a;
    for (const Qso &q : m_qsos)
        a << Lan::qsoToJson(q);
    for (auto it = m_tombstones.cbegin(); it != m_tombstones.cend(); ++it)
        a << QJsonObject{{"u", it.key()}, {"up", it.value()}, {"del", 1}};
    return a;
}

void RemoteSync::reconcile(bool pullAll)
{
    if (!m_worker || m_state != State::Online || m_busyPull)
        return;
    m_busyPull = true;
    const QString key = m_key;
    const QJsonArray local = localStates();
    const qint64 since = pullAll ? 0 : m_lastRev;
    QMetaObject::invokeMethod(m_worker, [w = m_worker, key, local, since] { w->reconcile(key, local, since); });
}

void RemoteSync::pushQso(const Qso &q)
{
    if (!m_worker || m_state != State::Online)
        return;                                 // sent by the next comparison
    const QString key = m_key;
    const QJsonObject o = Lan::qsoToJson(q);
    QMetaObject::invokeMethod(m_worker, [w = m_worker, key, o] { w->push(key, o); });
}

void RemoteSync::pushDelete(const QString &uuid, qint64 updated)
{
    if (!m_worker || m_state != State::Online)
        return;
    const QString key = m_key;
    const QJsonObject o{{"u", uuid}, {"up", updated}, {"del", 1}};
    QMetaObject::invokeMethod(m_worker, [w = m_worker, key, o] { w->push(key, o); });
}

#include "RemoteSync.moc"
