#pragma once

#include "Lan.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QTableWidget;
class QTextBrowser;

// "Network" window: the other stations (frequency, band, mode, CQ / S&P, QSOs, last heard)
// and the chat between operators.
class NetworkPanel : public QWidget
{
    Q_OBJECT
public:
    explicit NetworkPanel(QWidget *parent = nullptr);

    void setState(bool active, const QString &myNode, const QString &info);
    void setStations(const QList<LanStation> &stations, const QString &myKey);
    void setServerState(const QString &text, const QString &color, const QString &error);
    void addChat(const QString &node, const QString &text, bool own);
    void focusChat();

signals:
    void chatEntered(const QString &text);

private:
    QLabel *m_state;
    QLabel *m_server;
    QTableWidget *m_table;
    QTextBrowser *m_chat;
    QLineEdit *m_input;
};
