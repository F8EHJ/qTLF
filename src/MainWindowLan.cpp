// MainWindow: network between qTLF stations (Lan, NetworkPanel).

#include "MainWindow.h"

#include "Lan.h"
#include "NetworkPanel.h"
#include "QsoLogModel.h"
#include "RemoteSync.h"

#include <QDockWidget>
#include <QLabel>
#include <QMenu>
#include <QStatusBar>
#include <QTableView>
#include <QTimer>

void MainWindow::setupLan()
{
    m_lan = new Lan(this);
    m_netPanel = new NetworkPanel(this);
    m_netDock = new QDockWidget(tr("Network"), this);
    m_netDock->setObjectName("dock_network");
    m_netDock->setWidget(m_netPanel);
    addDockWidget(Qt::RightDockWidgetArea, m_netDock);
    m_netDock->hide();

    m_lanLabel = new QLabel(this);
    m_lanLabel->setTextFormat(Qt::RichText);
    m_lanLabel->hide();
    connect(m_lanLabel, &QLabel::linkActivated, this, [this] { m_netDock->show(); m_netDock->raise(); });
    statusBar()->addPermanentWidget(m_lanLabel);
    m_serverLabel = new QLabel(this);
    m_serverLabel->setTextFormat(Qt::RichText);
    m_serverLabel->hide();
    connect(m_serverLabel, &QLabel::linkActivated, this, [this] { m_netDock->show(); m_netDock->raise(); });
    statusBar()->addPermanentWidget(m_serverLabel);

    // ---- remote server (MariaDB): same incoming path as the network
    m_server = new RemoteSync(this);
    connect(m_server, &RemoteSync::qsoReceived, this, [this](const Qso &q) {
        m_lanQsoIn << q;
        if (!m_lanFlushPending) {
            m_lanFlushPending = true;
            QTimer::singleShot(150, this, &MainWindow::flushLanIncoming);
        }
    });
    connect(m_server, &RemoteSync::deleteReceived, this, [this](const QString &uuid, qint64 updated) {
        m_lanDelIn << qMakePair(uuid, updated);
        if (!m_lanFlushPending) {
            m_lanFlushPending = true;
            QTimer::singleShot(150, this, &MainWindow::flushLanIncoming);
        }
    });
    connect(m_server, &RemoteSync::stateChanged, this, &MainWindow::updateLanState);
    connect(m_model, &QsoLogModel::localChange, m_server, &RemoteSync::pushQso);
    connect(m_model, &QsoLogModel::localDelete, m_server, &RemoteSync::pushDelete);

    // ---- received
    connect(m_lan, &Lan::qsoReceived, this, [this](const Qso &q) {
        m_lanQsoIn << q;
        if (!m_lanFlushPending) {
            m_lanFlushPending = true;
            QTimer::singleShot(150, this, &MainWindow::flushLanIncoming);
        }
    });
    connect(m_lan, &Lan::deleteReceived, this, [this](const QString &uuid, qint64 updated) {
        m_lanDelIn << qMakePair(uuid, updated);
        if (!m_lanFlushPending) {
            m_lanFlushPending = true;
            QTimer::singleShot(150, this, &MainWindow::flushLanIncoming);
        }
    });
    connect(m_lan, &Lan::syncRequested, this, [this](const QHostAddress &from, quint16 port) {
        m_lan->sendLog(from, port, m_model->qsos(), m_model->tombstones());
    });
    connect(m_lan, &Lan::serialReceived, this, [this](int n) {
        m_model->noteSerialUsed(n);
        if (m_entry->call().isEmpty())             // not in the middle of a QSO
            updateExchSent();
    });
    connect(m_lan, &Lan::chatReceived, this, [this](const QString &node, const QString &text) {
        m_netPanel->addChat(node, text, false);
        statusBar()->showMessage(tr("Message from %1: %2").arg(node, text), 15000);
        if (!m_netDock->isVisible())
            m_netDock->show();
    });
    connect(m_lan, &Lan::stationsChanged, this, &MainWindow::updateLanState);
    connect(m_lan, &Lan::nodeConflict, this, [this](const QString &node, const QString &addr) {
        m_lanError = tr("another station (%1) also uses the name %2: change it in Configuration › Network")
                         .arg(addr, node);
        statusBar()->showMessage(tr("Network: %1").arg(m_lanError), 15000);
        updateLanState();
    });

    // ---- sent: what is logged / edited / deleted here
    connect(m_model, &QsoLogModel::localChange, m_lan, &Lan::sendQso);
    connect(m_model, &QsoLogModel::localDelete, m_lan, &Lan::sendDelete);
    connect(m_model, &QsoLogModel::logChanged, this, [this] {
        if (m_lan)
            m_lan->setLogState(m_model->rowCount(), m_model->digest());
        if (m_server)
            m_server->setLocalLog(m_model->qsos(), m_model->tombstones());
    });
    connect(m_netPanel, &NetworkPanel::chatEntered, this, &MainWindow::sendChat);

    // own frequency / band / mode / CQ-S&P: sent when it changes (and every 10 s by Lan)
    auto *t = new QTimer(this);
    connect(t, &QTimer::timeout, this, [this] {
        if (!m_lan || !m_lan->isActive())
            return;
        m_lan->setStatus(m_entry->frequency(), m_entry->band(), m_entry->mode(), m_cqMode ? "CQ" : "S&P");
        m_netPanel->setStations(m_lan->stations(), Lan::contestKey(m_contest));   // "heard" column
    });
    t->start(2000);

    applyLanConfig();
}

void MainWindow::applyLanConfig()
{
    const LanConfig cfg = LanConfig::load();
    m_model->setNode(cfg.node);
    m_lanError.clear();
    m_lan->stop();
    if (cfg.enabled) {
        m_lan->setContestKey(Lan::contestKey(m_contest));
        m_lan->setLogState(m_model->rowCount(), m_model->digest());
        m_lan->setStatus(m_entry->frequency(), m_entry->band(), m_entry->mode(), m_cqMode ? "CQ" : "S&P");
        QString err;
        if (!m_lan->start(cfg, &err))
            m_lanError = err;
    }
    // remote server: independent of the network between stations (e.g. a PC far away, by VPN)
    const ServerConfig server = ServerConfig::load();
    m_server->setLocalLog(m_model->qsos(), m_model->tombstones());
    m_server->start(server, Lan::contestKey(m_contest));

    // "Station" column of the log: with the network, or when the log has QSOs of other stations
    bool others = false;
    for (const Qso &q : m_model->qsos())
        if (!q.node.isEmpty() && q.node != cfg.node) { others = true; break; }
    m_view->setColumnHidden(QsoLogModel::ColStation, !(cfg.enabled || server.enabled || others));
    updateLanState();
}

void MainWindow::updateLanState()
{
    const bool active = m_lan->isActive();
    const LanConfig cfg = LanConfig::load();
    int online = 0;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString key = Lan::contestKey(m_contest);
    for (const LanStation &s : m_lan->stations())
        if (now - s.lastSeenMs <= Lan::OfflineAfterMs && s.key == key)
            ++online;
    if (!cfg.enabled) {
        m_lanLabel->hide();
    } else {
        m_lanLabel->show();
        QString text = active ? tr("LAN %1: %n other station(s)", nullptr, online).arg(cfg.node)
                              : tr("LAN off");
        const bool error = !m_lanError.isEmpty();
        m_lanLabel->setText(QString("<a href='net' style='text-decoration:none; color:%1'>%2</a>")
                                .arg(error ? "#dc3545" : (online ? "#198754" : "#888"), text.toHtmlEscaped()));
        m_lanLabel->setToolTip(error ? m_lanError : tr("Click: Network window (stations, chat)"));
    }
    m_netPanel->setState(active, cfg.node, active ? tr("UDP port %1").arg(cfg.port) + (m_lanError.isEmpty() ? QString() : " — " + m_lanError)
                                                  : (cfg.enabled ? m_lanError : QString()));
    m_netPanel->setStations(m_lan->stations(), key);

    // remote server
    QString stext, color;
    switch (m_server->state()) {
    case RemoteSync::State::Off: break;
    case RemoteSync::State::Connecting: stext = tr("Server: connecting…"); color = "#888"; break;
    case RemoteSync::State::Online: stext = tr("Server %1: OK").arg(m_server->serverName()); color = "#198754"; break;
    case RemoteSync::State::Offline: stext = tr("Server %1: unreachable").arg(m_server->serverName()); color = "#dc3545"; break;
    }
    if (stext.isEmpty()) {
        m_serverLabel->hide();
    } else {
        m_serverLabel->show();
        m_serverLabel->setText(QString("<a href='net' style='text-decoration:none; color:%1'>%2</a>")
                                   .arg(color, stext.toHtmlEscaped()));
        m_serverLabel->setToolTip(m_server->lastError().isEmpty()
                                      ? tr("Remote server: QSOs shared and kept (Configuration › Network)")
                                      : m_server->lastError());
    }
    m_netPanel->setServerState(stext, color, m_server->lastError());
}

void MainWindow::flushLanIncoming()
{
    m_lanFlushPending = false;
    bool changed = false;
    for (const Qso &q : std::as_const(m_lanQsoIn))
        changed |= m_model->applyRemote(q, false);
    for (const auto &d : std::as_const(m_lanDelIn))
        changed |= m_model->applyRemoteDelete(d.first, d.second, false);
    m_lanQsoIn.clear();
    m_lanDelIn.clear();
    if (!changed)
        return;
    m_model->notifyChanged();                      // one rescoring for the whole batch
    if (m_entry->call().isEmpty())
        updateExchSent();                          // next serial number (shared)
    else
        onCallEdited(m_entry->call());             // DUPE / worked on, with the new QSOs
    if (!m_view->isColumnHidden(QsoLogModel::ColStation))
        return;
    m_view->setColumnHidden(QsoLogModel::ColStation, false);
}

void MainWindow::sendChat(const QString &text)
{
    if (!m_lan->isActive()) {
        statusBar()->showMessage(tr("Network off: Configuration › Network"), 5000);
        return;
    }
    m_lan->sendChat(text);
    m_netPanel->addChat(m_lan->node(), text, true);
}
