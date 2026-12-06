#pragma once

#include "Types.h"

#include <QHash>
#include <QHostAddress>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>

class QTimer;
class QUdpSocket;

// Network between qTLF stations on the local network (multi-operator, spectator PC), in the
// manner of TLF's LAN mode: no server, every station keeps its own complete log and the
// stations send each other small UDP datagrams (JSON, one message per datagram):
//
//   st   status, every 10 s and when it changes: station name, frequency, band, mode, CQ / S&P,
//        number of QSOs and fingerprint of the log (stations whose fingerprints differ ask each
//        other for their log: lost datagrams and stations started late catch up by themselves)
//   q    a QSO logged or edited          d   a QSO deleted
//   c    chat line                       sn  serial number used (shared serial numbers)
//   sr   "send me your log"              qs  part of a log (answer to sr)
//
// Only messages of the same contest are used: key = rules id + date + my call, so every
// station must open the same contest (same rules, date and callsign). Every QSO has a uuid;
// for the same QSO the newest change wins (the clocks of the PCs must be right: NTP).
struct LanConfig
{
    bool enabled = false;
    QString node;               // station name shown to the others (default: computer name)
    int port = 7373;            // UDP port, the same on every station
    QString peers;              // "192.168.1.12 192.168.1.13:7374"; empty = broadcast on the LAN
    static LanConfig load();
    void save() const;
    static QString defaultNode();
};

struct LanStation
{
    QString node;
    QString instance;
    QHostAddress address;
    quint16 port = 0;
    QString key;                // contest key (empty / other = another contest)
    double freqKhz = 0;
    QString band, mode, op;     // op: "CQ" or "S&P"
    int qsos = 0;
    QString digest;
    qint64 lastSeenMs = 0;
};

class Lan : public QObject
{
    Q_OBJECT
public:
    explicit Lan(QObject *parent = nullptr);
    ~Lan() override;

    static constexpr int OfflineAfterMs = 35000;    // a station not heard for 35 s is shown offline

    bool start(const LanConfig &cfg, QString *error = nullptr);
    void stop();
    bool isActive() const { return m_socket != nullptr; }
    QString node() const { return m_cfg.node; }
    int port() const { return m_cfg.port; }

    void setContestKey(const QString &key) { m_key = key; }
    static QString contestKey(const ContestInfo &c);
    // own station state (sent with the next status message; a change is sent within ~1 s)
    void setStatus(double freqKhz, const QString &band, const QString &mode, const QString &op);
    void setLogState(int qsos, const QString &digest);

    void sendQso(const Qso &q);
    void sendDelete(const QString &uuid, qint64 updated);
    void sendChat(const QString &text);
    void sendSerial(int n);
    void requestSync();                                         // to every station
    // answer to a sync request: the whole log (QSOs + deletions) to one station
    void sendLog(const QHostAddress &to, quint16 port, const QVector<Qso> &qsos,
                 const QHash<QString, qint64> &tombstones);

    QList<LanStation> stations() const { return m_stations.values(); }

    static QJsonObject qsoToJson(const Qso &q);
    static Qso qsoFromJson(const QJsonObject &o);

signals:
    void qsoReceived(const Qso &q);
    void deleteReceived(const QString &uuid, qint64 updated);
    void chatReceived(const QString &node, const QString &text);
    void serialReceived(int n);
    void syncRequested(const QHostAddress &from, quint16 port);
    void stationsChanged();
    void nodeConflict(const QString &node, const QString &address);   // another station has my name
    void error(const QString &message);

private:
    void onReadyRead();
    void handle(const QJsonObject &o, const QHostAddress &from, quint16 port);
    QJsonObject message(const QString &type) const;
    void broadcast(const QJsonObject &o);                       // to the peers / the LAN
    void sendTo(const QJsonObject &o, const QHostAddress &to, quint16 port);
    void sendStatus();
    void pump();                                                // queued datagrams (log transfers)
    QList<QPair<QHostAddress, quint16>> destinations() const;

    LanConfig m_cfg;
    QUdpSocket *m_socket = nullptr;
    QTimer *m_heartbeat = nullptr;
    QTimer *m_pumpTimer = nullptr;
    QString m_instance;                 // random id of this running qTLF (own datagrams are ignored)
    mutable quint32 m_seq = 0;
    QString m_key;
    double m_freq = 0;
    QString m_band, m_mode, m_op;
    int m_qsos = 0;
    QString m_digest;
    bool m_statusPending = false;
    QHash<QString, LanStation> m_stations;      // instance -> station
    QHash<QString, qint64> m_lastSyncAsk;       // instance -> time of my last sync request to it
    QSet<QString> m_seen;                       // "instance:seq" already handled (duplicates)
    QList<QString> m_seenOrder;
    struct Pending { QByteArray data; QHostAddress to; quint16 port; };
    QList<Pending> m_queue;
};
