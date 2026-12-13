#include "DialogFit.h"

#include <QApplication>
#include <QCursor>
#include <QDialog>
#include <QFormLayout>
#include <QFrame>
#include <QLabel>
#include <QVBoxLayout>
#include <QTextDocument>
#include <cmath>
#include <QScreen>
#include <QScrollArea>
#include <QTabWidget>

namespace DialogFit {

void updateHeight(QLabel *l)
{
    if (l->width() <= 0)
        return;
    // exact height of the (rich) text at the real width of the label
    QTextDocument doc;
    doc.setDefaultFont(l->font());
    doc.setDocumentMargin(0);
    if (Qt::mightBeRichText(l->text()))
        doc.setHtml(l->text());
    else
        doc.setPlainText(l->text());
    const QMargins m = l->contentsMargins();
    doc.setTextWidth(l->width() - m.left() - m.right());
    const int h = l->text().isEmpty() ? 0 : int(std::ceil(doc.size().height())) + m.top() + m.bottom() + 2;
    if (l->height() != h || l->minimumHeight() != h)
        l->setFixedHeight(h);
}

namespace {
class HeightForWidth : public QObject
{
public:
    using QObject::QObject;
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Resize)
            updateHeight(static_cast<QLabel *>(o));
        return false;
    }
};
}

void heightFollowsWidth(QLabel *label)
{
    label->installEventFilter(new HeightForWidth(label));
}

QScrollArea *scroll(QWidget *page)
{
    auto *sa = new QScrollArea;
    sa->setWidgetResizable(true);
    sa->setFrameShape(QFrame::NoFrame);
    sa->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);   // only if really too narrow
    sa->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    // short page: the fields stay at the top instead of spreading over the whole height
    auto *holder = new QWidget;
    auto *hl = new QVBoxLayout(holder);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(0);
    hl->addWidget(page, 0);
    hl->addStretch(1);
    page->show();                               // removeTab() left it hidden
    sa->setWidget(holder);
    holder->setAutoFillBackground(false);
    // same background as the tab page (no grey band under the form)
    sa->setBackgroundRole(QPalette::NoRole);
    sa->viewport()->setAutoFillBackground(false);
    page->setAutoFillBackground(false);
    for (QFormLayout *f : page->findChildren<QFormLayout *>())
        f->setRowWrapPolicy(QFormLayout::WrapLongRows);
    if (QFormLayout *f = qobject_cast<QFormLayout *>(page->layout()))
        f->setRowWrapPolicy(QFormLayout::WrapLongRows);
    return sa;
}

void scrollTabs(QTabWidget *tabs)
{
    for (int i = 0; i < tabs->count(); ++i) {
        QWidget *page = tabs->widget(i);
        if (qobject_cast<QScrollArea *>(page) || page->findChild<QScrollArea *>()) {
            for (QFormLayout *f : page->findChildren<QFormLayout *>())
                f->setRowWrapPolicy(QFormLayout::WrapLongRows);
            continue;                           // already scrolls (Keyer, CW messages, Network)
        }
        const QString text = tabs->tabText(i);
        const QIcon icon = tabs->tabIcon(i);
        tabs->removeTab(i);
        tabs->insertTab(i, scroll(page), icon, text);
    }
}

void fit(QDialog *dlg, QSize wanted)
{
    QScreen *screen = nullptr;
    if (QWidget *p = dlg->parentWidget())
        screen = p->screen();
    if (!screen)
        screen = QGuiApplication::screenAt(QCursor::pos());
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    if (!screen) {
        dlg->resize(wanted);
        return;
    }
    const QRect avail = screen->availableGeometry();       // without the task bar
    const int titleBar = 40;                                // window frame, not known before show
    const int w = qMin(wanted.width(), avail.width() - 16);
    const int h = qMin(wanted.height(), avail.height() - titleBar - 8);
    dlg->resize(w, h);
    const int x = avail.x() + (avail.width() - w) / 2;
    // high window: its top at the top of the screen (the title bar must stay reachable)
    const int y = (h + titleBar >= avail.height() - 80) ? avail.y()
                                                         : avail.y() + (avail.height() - h - titleBar) / 2;
    dlg->move(x, y);                                        // move() = position of the frame
}

}   // namespace DialogFit
