#include "Lan.h"

#include <QDateTime>
#include <QHostInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkInterface>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QUdpSocket>
#include <QUuid>

namespace {
constexpr int HeartbeatMs = 10000;      // status message
constexpr int SyncAskMinMs = 30000;     // at most one log request to the same station per 30 s
constexpr int MaxDatagram = 1200;       // log transfer: datagrams below the Ethernet MTU
constexpr int SeenMax = 4000;           // remembered message ids (duplicates)

qint64 nowMs() { return QDateTime::currentMSecsSinceEpoch(); }
}

// ===================================================================== LanConfig

LanConfig LanConfig::load()
{
    LanConfig c;
    QSettings s;
    s.beginGroup("lan");
    c.enabled = s.value("enabled", false).toBool();
    c.node = s.value("node").toString().trimmed();
    c.port = qBound(1024, s.value("port", c.port).toInt(), 65535);
    c.peers = s.value("peers").toString().trimmed();
    s.endGroup();
    if (c.node.isEmpty())
        c.node = defaultNode();
    return c;
}

void LanConfig::save() const
{
    QSettings s;
    s.beginGroup("lan");
    s.setValue("enabled", enabled);
    s.setValue("node", node);
    s.setValue("port", port);
    s.setValue("peers", peers);
    s.endGroup();
}

QString LanConfig::defaultNode()
{
    QString h = QHostInfo::localHostName().section('.', 0, 0).toUpper();
    return h.isEmpty() ? QStringLiteral("QTLF") : h.left(16);
}

// ===================================================================== Lan

Lan::Lan(QObject *parent) : QObject(parent)
{
    m_instance = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
}

Lan::~Lan()
{
    blockSignals(true);         // no stationsChanged() to a window being destroyed
    stop();
}

QString Lan::contestKey(const ContestInfo &c)
{
    return c.rulesId + '|' + c.date.toString("yyyy-MM-dd") + '|' + c.myCall.trimmed().toUpper();
}

bool Lan::start(const LanConfig &cfg, QString *error)
{
    stop();
    m_cfg = cfg;
    m_socket = new QUdpSocket(this);
    // ShareAddress: several qTLF on one PC (tests) may listen on the same port (broadcasts)
    if (!m_socket->bind(QHostAddress::AnyIPv4, quint16(cfg.port),
                        QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        const QString e = tr("UDP port %1: %2").arg(cfg.port).arg(m_socket->errorString());
        delete m_socket;
        m_socket = nullptr;
        if (error) *error = e;
        return false;
    }
    connect(m_socket, &QUdpSocket::readyRead, this, &Lan::onReadyRead);
    m_heartbeat = new QTimer(this);
    connect(m_heartbeat, &QTimer::timeout, this, [this] {
        sendStatus();
        // stations gone: shown offline, forgotten after 10 minutes
        const qint64 now = nowMs();
        for (auto it = m_stations.begin(); it != m_stations.end();)
            it = now - it->lastSeenMs > 600000 ? m_stations.erase(it) : std::next(it);
        emit stationsChanged();
    });
    m_heartbeat->start(HeartbeatMs);
    m_pumpTimer = new QTimer(this);
    m_pumpTimer->setInterval(5);
    connect(m_pumpTimer, &QTimer::timeout, this, &Lan::pump);
    m_stations.clear();
    m_lastSyncAsk.clear();
    QTimer::singleShot(200, this, [this] { sendStatus(); requestSync(); });
    return true;
}

void Lan::stop()
{
    delete m_heartbeat;
    m_heartbeat = nullptr;
    delete m_pumpTimer;
    m_pumpTimer = nullptr;
    m_queue.clear();
    if (m_socket) {
        m_socket->close();
        delete m_socket;
        m_socket = nullptr;
    }
    m_stations.clear();
    emit stationsChanged();
}

QList<QPair<QHostAddress, quint16>> Lan::destinations() const
{
    QList<QPair<QHostAddress, quint16>> out;
    const QStringList peers = m_cfg.peers.split(QRegularExpression("[\\s,;]+"), Qt::SkipEmptyParts);
    for (const QString &p : peers) {
        QString host = p;
        quint16 port = quint16(m_cfg.port);
        const int colon = p.lastIndexOf(':');
        if (colon > 0) {
            host = p.left(colon);
            port = quint16(p.mid(colon + 1).toUInt());
        }
        QHostAddress a(host);
        if (!a.isNull() && port)
            out << qMakePair(a, port);
    }
    if (!out.isEmpty())
        return out;
    // no peer given: broadcast on every IPv4 network of this PC
    for (const QNetworkInterface &nif : QNetworkInterface::allInterfaces()) {
        const auto f = nif.flags();
        if (!(f & QNetworkInterface::IsUp) || !(f & QNetworkInterface::IsRunning)
            || !(f & QNetworkInterface::CanBroadcast) || (f & QNetworkInterface::IsLoopBack))
            continue;
        for (const QNetworkAddressEntry &e : nif.addressEntries())
            if (e.ip().protocol() == QAbstractSocket::IPv4Protocol && !e.broadcast().isNull())
                out << qMakePair(e.broadcast(), quint16(m_cfg.port));
    }
    if (out.isEmpty())
        out << qMakePair(QHostAddress(QHostAddress::Broadcast), quint16(m_cfg.port));
    return out;
}

QJsonObject Lan::message(const QString &type) const
{
    QJsonObject o;
    o["app"] = "qTLF";
    o["v"] = 1;
    o["t"] = type;
    o["i"] = m_instance;
    o["s"] = qint64(++m_seq);
    o["n"] = m_cfg.node;
    o["k"] = m_key;
    return o;
}

void Lan::broadcast(const QJsonObject &o)
{
    if (!m_socket)
        return;
    const QByteArray data = QJsonDocument(o).toJson(QJsonDocument::Compact);
    for (const auto &d : destinations())
        m_socket->writeDatagram(data, d.first, d.second);
}

void Lan::sendTo(const QJsonObject &o, const QHostAddress &to, quint16 port)
{
    if (m_socket)
        m_socket->writeDatagram(QJsonDocument(o).toJson(QJsonDocument::Compact), to, port);
}

void Lan::setStatus(double freqKhz, const QString &band, const QString &mode, const QString &op)
{
    const bool changed = band != m_band || mode != m_mode || op != m_op || qAbs(freqKhz - m_freq) >= 0.5;
    m_freq = freqKhz;
    m_band = band;
    m_mode = mode;
    m_op = op;
    if (changed && isActive() && !m_statusPending) {
        m_statusPending = true;
        QTimer::singleShot(1000, this, [this] { m_statusPending = false; sendStatus(); });
    }
}

void Lan::setLogState(int qsos, const QString &digest)
{
    m_qsos = qsos;
    m_digest = digest;
}

void Lan::sendStatus()
{
    QJsonObject o = message("st");
    o["f"] = m_freq;
    o["b"] = m_band;
    o["m"] = m_mode;
    o["op"] = m_op;
    o["q"] = m_qsos;
    o["dg"] = m_digest;
    broadcast(o);
}

QJsonObject Lan::qsoToJson(const Qso &q)
{
    QJsonObject o;
    o["u"] = q.uuid;
    o["t"] = q.utc.toUTC().toString(Qt::ISODate);
    o["b"] = q.band;
    if (q.freqKhz > 0) o["f"] = q.freqKhz;
    o["m"] = q.mode;
    o["c"] = q.call;
    o["rs"] = q.rstSent;
    o["rr"] = q.rstRcvd;
    o["xs"] = q.exchSent;
    o["xr"] = q.exchRcvd;
    if (q.tagged) o["g"] = 1;
    if (!q.comment.isEmpty()) o["cm"] = q.comment;
    o["o"] = q.node;
    o["up"] = q.updated;
    return o;
}

Qso Lan::qsoFromJson(const QJsonObject &o)
{
    Qso q;
    q.uuid = o["u"].toString();
    q.utc = QDateTime::fromString(o["t"].toString(), Qt::ISODate).toUTC();
    q.band = o["b"].toString();
    q.freqKhz = o["f"].toDouble();
    q.mode = o["m"].toString();
    q.call = o["c"].toString().toUpper();
    q.rstSent = o["rs"].toString();
    q.rstRcvd = o["rr"].toString();
    q.exchSent = o["xs"].toString();
    q.exchRcvd = o["xr"].toString();
    q.tagged = o["g"].toInt() != 0;
    q.comment = o["cm"].toString();
    q.node = o["o"].toString();
    q.updated = o["up"].toVariant().toLongLong();
    return q;
}

void Lan::sendQso(const Qso &q)
{
    if (!isActive()) return;
    QJsonObject o = message("q");
    o["q"] = qsoToJson(q);
    broadcast(o);
}

void Lan::sendDelete(const QString &uuid, qint64 updated)
{
    if (!isActive()) return;
    QJsonObject o = message("d");
    o["u"] = uuid;
    o["up"] = updated;
    broadcast(o);
}

void Lan::sendChat(const QString &text)
{
    if (!isActive() || text.trimmed().isEmpty()) return;
    QJsonObject o = message("c");
    o["x"] = text.trimmed().left(400);
    broadcast(o);
}

void Lan::sendSerial(int n)
{
    if (!isActive() || n <= 0) return;
    QJsonObject o = message("sn");
    o["nr"] = n;
    broadcast(o);
}

void Lan::requestSync()
{
    if (!isActive()) return;
    broadcast(message("sr"));
}

void Lan::sendLog(const QHostAddress &to, quint16 port, const QVector<Qso> &qsos,
                  const QHash<QString, qint64> &tombstones)
{
    if (!isActive()) return;
    // several QSOs per datagram, every datagram below MaxDatagram bytes; sent by pump()
    auto flush = [&](QJsonArray &qa, QJsonArray &da) {
        if (qa.isEmpty() && da.isEmpty())
            return;
        QJsonObject o = message("qs");
        o["qs"] = qa;
        o["ds"] = da;
        m_queue << Pending{QJsonDocument(o).toJson(QJsonDocument::Compact), to, port};
        qa = QJsonArray();
        da = QJsonArray();
    };
    QJsonArray qa, da;
    int size = 0;
    for (const Qso &q : qsos) {
        const QJsonObject j = qsoToJson(q);
        const int len = int(QJsonDocument(j).toJson(QJsonDocument::Compact).size()) + 1;
        if (size + len > MaxDatagram - 150) { flush(qa, da); size = 0; }
        qa << j;
        size += len;
    }
    for (auto it = tombstones.cbegin(); it != tombstones.cend(); ++it) {
        const int len = int(it.key().size()) + 24;
        if (size + len > MaxDatagram - 150) { flush(qa, da); size = 0; }
        da << QJsonArray{it.key(), it.value()};
        size += len;
    }
    flush(qa, da);
    if (m_pumpTimer && !m_pumpTimer->isActive())
        m_pumpTimer->start();
}

void Lan::pump()
{
    // a few datagrams every 5 ms: a 3000-QSO log (~600 datagrams) takes about 1 s
    for (int i = 0; i < 4 && !m_queue.isEmpty(); ++i) {
        const Pending p = m_queue.takeFirst();
        if (m_socket)
            m_socket->writeDatagram(p.data, p.to, p.port);
    }
    if (m_queue.isEmpty() && m_pumpTimer)
        m_pumpTimer->stop();
}

void Lan::onReadyRead()
{
    while (m_socket && m_socket->hasPendingDatagrams()) {
        QByteArray data;
        data.resize(int(m_socket->pendingDatagramSize()));
        QHostAddress from;
        quint16 port = 0;
        m_socket->readDatagram(data.data(), data.size(), &from, &port);
        const QJsonDocument doc = QJsonDocument::fromJson(data);
        if (!doc.isObject())
            continue;
        const QJsonObject o = doc.object();
        if (o["app"].toString() != "qTLF" || o["v"].toInt() != 1)
            continue;
        handle(o, from, port);
    }
}

void Lan::handle(const QJsonObject &o, const QHostAddress &from, quint16 port)
{
    const QString instance = o["i"].toString();
    if (instance.isEmpty() || instance == m_instance)
        return;                                 // my own broadcast
    // the same message may arrive twice (several broadcast addresses): handled once
    const QString id = instance + ':' + QString::number(o["s"].toVariant().toLongLong());
    if (m_seen.contains(id))
        return;
    m_seen.insert(id);
    m_seenOrder << id;
    if (m_seenOrder.size() > SeenMax)
        m_seen.remove(m_seenOrder.takeFirst());

    const QString type = o["t"].toString();
    const QString node = o["n"].toString();
    const QString key = o["k"].toString();
    QHostAddress addr = from;
    if (addr.protocol() == QAbstractSocket::IPv6Protocol) {    // ::ffff:192.168.1.12
        bool ok = false;
        const quint32 v4 = addr.toIPv4Address(&ok);
        if (ok) addr = QHostAddress(v4);
    }

    if (!m_stations.contains(instance)) {
        // the same station restarted (new instance id): its old entry goes
        for (auto it = m_stations.begin(); it != m_stations.end();)
            it = (it->node == node && it->address == addr) ? m_stations.erase(it) : std::next(it);
    }
    LanStation &st = m_stations[instance];
    const bool isNew = st.instance.isEmpty();
    st.instance = instance;
    st.node = node;
    st.address = addr;
    st.port = port;
    st.key = key;
    st.lastSeenMs = nowMs();
    if (isNew && node.compare(m_cfg.node, Qt::CaseInsensitive) == 0)
        emit nodeConflict(node, addr.toString());

    if (type == "st") {
        st.freqKhz = o["f"].toDouble();
        st.band = o["b"].toString();
        st.mode = o["m"].toString();
        st.op = o["op"].toString();
        st.qsos = o["q"].toInt();
        st.digest = o["dg"].toString();
        // same contest, other log: ask for its log (at most once per 30 s)
        if (key == m_key && !m_key.isEmpty() && !st.digest.isEmpty() && st.digest != m_digest
            && nowMs() - m_lastSyncAsk.value(instance) > SyncAskMinMs) {
            m_lastSyncAsk[instance] = nowMs();
            sendTo(message("sr"), addr, port);
        }
        if (isNew)                              // a station just started: it gets my status now
            sendStatus();
        emit stationsChanged();
        return;
    }
    if (isNew)
        emit stationsChanged();
    if (type == "c") {                          // chat: whatever the contest
        emit chatReceived(node, o["x"].toString());
        return;
    }
    if (key != m_key || m_key.isEmpty())
        return;                                 // another contest
    if (type == "q") {
        emit qsoReceived(qsoFromJson(o["q"].toObject()));
    } else if (type == "d") {
        emit deleteReceived(o["u"].toString(), o["up"].toVariant().toLongLong());
    } else if (type == "sn") {
        emit serialReceived(o["nr"].toInt());
    } else if (type == "sr") {
        emit syncRequested(addr, port);
    } else if (type == "qs") {
        for (const QJsonValue &v : o["qs"].toArray())
            emit qsoReceived(qsoFromJson(v.toObject()));
        for (const QJsonValue &v : o["ds"].toArray()) {
            const QJsonArray a = v.toArray();
            emit deleteReceived(a.at(0).toString(), a.at(1).toVariant().toLongLong());
        }
    }
}
