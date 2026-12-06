#include "TableStyle.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QPalette>
#include <QPointer>
#include <QStyle>
#include <QStyleFactory>

namespace TableStyle {

void apply(QAbstractItemView *view)
{
    if (!view)
        return;
    // one Fusion style object for all the tables (setStyle() does not take ownership)
    static QPointer<QStyle> fusion;
    if (!fusion) {
        fusion = QStyleFactory::create("Fusion");
        if (fusion)
            fusion->setParent(qApp);
    }
    if (fusion)
        view->setStyle(fusion);

    // selection: Fusion's light blue, also when the table has not the focus (the cursor is
    // usually in the Call field), text in white
    QPalette pal = view->palette();
    const QColor highlight(48, 140, 198);       // #308cc6
    for (QPalette::ColorGroup g : {QPalette::Active, QPalette::Inactive}) {
        pal.setColor(g, QPalette::Highlight, highlight);
        pal.setColor(g, QPalette::HighlightedText, Qt::white);
    }
    view->setPalette(pal);
}

}   // namespace TableStyle
