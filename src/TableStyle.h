#pragma once

class QAbstractItemView;

// Same look for every table of qTLF on Windows and Linux: Qt's "Fusion" style for the table only
// (no rounded box around each cell, no hover colouring, no blue bar in front of the selected cell
// as with the Windows 11 style), and a fixed light-blue selection over the whole row with white
// text (the callsign, in bold, becomes white bold). Buttons, menus, dialogs keep the system look.
namespace TableStyle {
void apply(QAbstractItemView *view);
}
