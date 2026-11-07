#include "Morse.h"

#include <QHash>

namespace Morse {

QString code(QChar c)
{
    static const QHash<QChar, QString> table = [] {
        QHash<QChar, QString> m;
        const char *t[][2] = {
            {"A", ".-"}, {"B", "-..."}, {"C", "-.-."}, {"D", "-.."}, {"E", "."}, {"F", "..-."},
            {"G", "--."}, {"H", "...."}, {"I", ".."}, {"J", ".---"}, {"K", "-.-"}, {"L", ".-.."},
            {"M", "--"}, {"N", "-."}, {"O", "---"}, {"P", ".--."}, {"Q", "--.-"}, {"R", ".-."},
            {"S", "..."}, {"T", "-"}, {"U", "..-"}, {"V", "...-"}, {"W", ".--"}, {"X", "-..-"},
            {"Y", "-.--"}, {"Z", "--.."},
            {"0", "-----"}, {"1", ".----"}, {"2", "..---"}, {"3", "...--"}, {"4", "....-"},
            {"5", "....."}, {"6", "-...."}, {"7", "--..."}, {"8", "---.."}, {"9", "----."},
            {".", ".-.-.-"}, {",", "--..--"}, {"?", "..--.."}, {"/", "-..-."}, {"=", "-...-"},
            {"+", ".-.-."}, {"-", "-....-"}, {"'", ".----."}, {":", "---..."}, {";", "-.-.-."},
            {"(", "-.--."}, {")", "-.--.-"}, {"\"", ".-..-."}, {"@", ".--.-."}, {"_", "..--.-"},
            // prosigns (same characters as cwdaemon)
            {"*", ".-.-."}, {"<", "...-.-"}, {"!", "...-."}, {"&", ".-..."}, {">", "-...-.-"},
        };
        for (auto &e : t)
            m.insert(QChar(e[0][0]), QString::fromLatin1(e[1]));
        return m;
    }();
    QChar u = c.toUpper();
    if (u.decompositionTag() == QChar::Canonical)       // É -> E, À -> A, Ç -> C
        u = u.decomposition().at(0);
    return table.value(u);
}

bool isSpeedMacro(QChar c, int *delta)
{
    if (c == '^') { if (delta) *delta = 2; return true; }
    if (c == '~') { if (delta) *delta = -2; return true; }
    return false;
}

int durationMs(const QString &text, const Timing &t0, bool cwdaemonPlusMinus)
{
    Timing t = t0;
    double ms = 0;
    for (const QChar c : text) {
        int d = 0;
        if (isSpeedMacro(c, &d) || (cwdaemonPlusMinus && (c == '+' || c == '-'))) {
            if (!d) d = c == '+' ? 2 : -2;
            t.wpm = qBound(4, t.wpm + d, 60);
            continue;
        }
        const double dot = t.dotMs();
        if (c == ' ') {
            ms += (t.wordSpace - t.letterSpace) * dot;
            continue;
        }
        const QString k = code(c);
        if (k.isEmpty())
            continue;
        for (int i = 0; i < k.size(); ++i)
            ms += (k[i] == '.' ? 1.0 : t.dashRatio) * dot + (i + 1 < k.size() ? t.elementSpace : t.letterSpace) * dot;
    }
    return int(ms);
}

}   // namespace Morse
