#pragma once

#include <QString>

// Morse code table and timing, shared by the keyers that build the CW themselves
// (serial DTR/RTS keyer) and by the duration estimate of auto-CQ.
//
// Timing (defaults = ITU-R M.1677-1, adjustable in Configuration › Keyer):
//   speed in words per minute, standard word "PARIS" = 50 dot units -> 1 dot = 1200 / wpm ms
//   dash = dashRatio dots (3)          space between elements of a character = elementSpace (1)
//   space between characters = letterSpace (3)        space between words = wordSpace (7)
//   weight -50..+50 (%, like cwdaemon): each mark (dot or dash) is longer by weight % of a dot,
//   the space that follows is shorter by the same amount, so the speed does not change.
namespace Morse {

struct Timing {
    int wpm = 20;
    int weight = 0;               // -50..50
    double dashRatio = 3.0;       // 2.0..5.0
    double elementSpace = 1.0;    // dot units
    double letterSpace = 3.0;
    double wordSpace = 7.0;

    double dotMs() const { return 1200.0 / (wpm > 0 ? wpm : 20); }
    void setDefaults() { *this = Timing{wpm, 0, 3.0, 1.0, 3.0, 7.0}; }
};

// ".-" for 'A'… "" for a character that has no Morse code (it is skipped).
// Letters, digits, . , ? / = + - ' : ; ( ) " @ and the prosign characters of qTLF:
//   * AR   = BT   < SK   ( KN   ! SN   & AS   > BK
QString code(QChar c);

// Speed-change macros understood by every keyer: ^ = +2 wpm, ~ = -2 wpm
// (cwdaemon: also its own + and -). Returns true for these two characters.
bool isSpeedMacro(QChar c, int *delta);

// Sending time of a text in ms. cwdaemonPlusMinus: + and - change the speed (cwdaemon)
// instead of being sent as signs.
int durationMs(const QString &text, const Timing &t, bool cwdaemonPlusMinus);

}   // namespace Morse
