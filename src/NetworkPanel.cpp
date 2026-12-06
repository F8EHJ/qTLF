#include "NetworkPanel.h"
#include "TableStyle.h"

#include <QDateTime>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTableWidget>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <algorithm>

NetworkPanel::NetworkPanel(QWidget *parent) : QWidget(parent)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(4, 4, 4, 4);
    m_state = new QLabel(this);
    m_state->setWordWrap(true);
    v->addWidget(m_state);
    m_server = new QLabel(this);
    m_server->setWordWrap(true);
    m_server->hide();
    v->addWidget(m_server);

    auto *split = new QSplitter(Qt::Vertical, this);
    m_table = new QTableWidget(0, 5, split);
    TableStyle::apply(m_table);
    m_table->setHorizontalHeaderLabels({tr("Station"), tr("kHz"), tr("Band"), tr("Op"), tr("QSOs")});
    m_table->verticalHeader()->hide();
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setFocusPolicy(Qt::NoFocus);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->verticalHeader()->setDefaultSectionSize(QFontMetrics(font()).height() + 6);

    auto *chatBox = new QWidget(split);
    auto *cv = new QVBoxLayout(chatBox);
    cv->setContentsMargins(0, 0, 0, 0);
    m_chat = new QTextBrowser(chatBox);
    m_chat->setFocusPolicy(Qt::NoFocus);
    m_chat->setOpenLinks(false);
    cv->addWidget(m_chat, 1);
    auto *row = new QHBoxLayout;
    m_input = new QLineEdit(chatBox);
    m_input->setPlaceholderText(tr("Message to the other stations (Enter)"));
    m_input->setMaxLength(400);
    auto *send = new QPushButton(tr("Send"), chatBox);
    send->setAutoDefault(false);
    send->setFocusPolicy(Qt::NoFocus);
    auto submit = [this] {
        const QString t = m_input->text().trimmed();
        if (t.isEmpty())
            return;
        emit chatEntered(t);
        m_input->clear();
    };
    connect(m_input, &QLineEdit::returnPressed, this, submit);
    connect(send, &QPushButton::clicked, this, submit);
    row->addWidget(m_input, 1);
    row->addWidget(send);
    cv->addLayout(row);
    split->addWidget(m_table);
    split->addWidget(chatBox);
    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 1);
    v->addWidget(split, 1);
}

void NetworkPanel::setState(bool active, const QString &myNode, const QString &info)
{
    if (!active) {
        m_state->setText(info.isEmpty() ? tr("Network off (Configuration › Network).")
                                        : QString("<span style='color:#dc3545'>%1</span>").arg(info.toHtmlEscaped()));
    } else {
        m_state->setText(tr("This station: <b>%1</b>").arg(myNode.toHtmlEscaped())
                         + (info.isEmpty() ? QString() : " — " + info.toHtmlEscaped()));
    }
    m_input->setEnabled(active);
}

void NetworkPanel::setStations(const QList<LanStation> &list, const QString &myKey)
{
    QList<LanStation> st = list;
    std::sort(st.begin(), st.end(), [](const LanStation &a, const LanStation &b) {
        return a.node.compare(b.node, Qt::CaseInsensitive) < 0;
    });
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    m_table->setRowCount(int(st.size()));
    for (int r = 0; r < st.size(); ++r) {
        const LanStation &s = st.at(r);
        const bool offline = now - s.lastSeenMs > Lan::OfflineAfterMs;
        const bool otherContest = s.key != myKey;
        const qint64 ago = qMax<qint64>(0, (now - s.lastSeenMs) / 1000);
        const QStringList cells = {
            s.node,
            s.freqKhz > 0 ? QString::number(s.freqKhz, 'f', 1) : QString(),
            s.band, s.op,
            otherContest ? tr("other contest") : QString::number(s.qsos),
        };
        for (int c = 0; c < cells.size(); ++c) {
            auto *it = new QTableWidgetItem(cells.at(c));
            it->setToolTip(QString("%1 — %2:%3 — %4").arg(s.node, s.address.toString()).arg(s.port)
                               .arg(offline ? tr("offline") : (ago < 2 ? tr("now") : tr("%1 s").arg(ago))));
            if (c == 0) {
                // name: dark green = heard recently (link OK), red = not heard any more
                QFont f = it->font();
                f.setBold(true);
                it->setFont(f);
                it->setForeground(offline ? QColor(220, 53, 69) : QColor(0, 110, 40));
            } else if (offline || otherContest) {
                it->setForeground(QColor(140, 140, 140));
            }
            if (c == 1 || c == 4)
                it->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_table->setItem(r, c, it);
        }
    }
}

void NetworkPanel::setServerState(const QString &text, const QString &color, const QString &error)
{
    m_server->setVisible(!text.isEmpty());
    m_server->setText(QString("<span style='color:%1'>%2</span>").arg(color, text.toHtmlEscaped())
                      + (error.isEmpty() ? QString() : QString("<br><small>%1</small>").arg(error.toHtmlEscaped())));
}

void NetworkPanel::addChat(const QString &node, const QString &text, bool own)
{
    const QString t = QDateTime::currentDateTimeUtc().toString("HH:mm");
    m_chat->append(QString("<span style='color:gray'>%1</span> <b%2>%3:</b> %4")
                       .arg(t, own ? QString() : QStringLiteral(" style='color:#0d6efd'"),
                            node.toHtmlEscaped(), text.toHtmlEscaped()));
}

void NetworkPanel::focusChat()
{
    m_input->setFocus();
}
