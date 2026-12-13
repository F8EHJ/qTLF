#pragma once

#include <QSize>

class QDialog;
class QLabel;
class QScrollArea;
class QTabWidget;
class QWidget;

// Dialogs that fit on small screens (laptop 1920 x 1080 at 125 / 150 % = 1536 x 864 / 1280 x 720
// usable): pages in vertical scroll areas, rows of forms that wrap (label above its field) when
// narrow, and a window never larger than the free area of its screen, its top (title bar) on
// screen.
namespace DialogFit {
// puts the page in a scroll area (vertical scroll bar when needed, width follows the window)
QScrollArea *scroll(QWidget *page);
// every tab page that has no scroll area yet gets one; forms wrap their long rows
void scrollTabs(QTabWidget *tabs);
// size = wanted, limited to the available area of the screen; centred, or at the top of the
// screen when it is (almost) as high as the screen. Call at the end of the constructor.
void fit(QDialog *dlg, QSize wanted);
// word-wrapped label in a form: its height follows its real width (no empty band under it)
void heightFollowsWidth(QLabel *label);
void updateHeight(QLabel *label);           // after setText()
}
