#pragma once

#include <QDialog>

class QTextBrowser;

// Help window that stays open beside the log (non-modal): rich text with a vertical scroll bar,
// fitted to the screen. Used by Help › Keys and commands (Ctrl+F1) and Help › Search syntax
// (Ctrl+Shift+F, ? button next to Find).
class HelpWindow : public QDialog
{
    Q_OBJECT
public:
    HelpWindow(const QString &title, const QString &html, QSize wanted, QWidget *parent);
    void setHtml(const QString &html);

private:
    QTextBrowser *m_text = nullptr;
};
