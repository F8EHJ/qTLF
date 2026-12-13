#include "HelpWindow.h"

#include "DialogFit.h"

#include <QDialogButtonBox>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>

HelpWindow::HelpWindow(const QString &title, const QString &html, QSize wanted, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(title);
    setModal(false);
    auto *lay = new QVBoxLayout(this);
    m_text = new QTextBrowser(this);
    m_text->setOpenExternalLinks(true);
    m_text->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_text->setFrameShape(QFrame::NoFrame);
    // same background as the window, like the former message box
    m_text->viewport()->setAutoFillBackground(false);
    m_text->setStyleSheet("QTextBrowser { background: transparent; }");
    lay->addWidget(m_text, 1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
    lay->addWidget(buttons);
    setHtml(html);
    DialogFit::fit(this, wanted);
}

void HelpWindow::setHtml(const QString &html)
{
    m_text->setHtml(html);
}
