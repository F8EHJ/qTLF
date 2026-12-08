#include "Cabrillo.h"

#include "ContestRules.h"

#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QSettings>
#include <QTextStream>

namespace Cabrillo {

static QString cabMode(const QString &m)
{
    const QString u = m.toUpper();
    if (u == "SSB" || u == "USB" || u == "LSB" || u == "AM") return "PH";
    if (u == "RTTY") return "RY";
    if (u == "FT8" || u == "FT4" || u == "PSK" || u == "DIGI") return "DG";
    return u.left(2);
}

// Width of a token when the template gives none: the columns of the Cabrillo 3.0 template
//   QSO: ***** ** yyyy-mm-dd nnnn ************* nnn ****** ************* nnn ****** n
// (freq right-aligned: "14025", " 3512", "   50", " 1.2G"). {token:N} / {token:>N} in the
// template wins; {token:0} = no width. A longer value is never cut (the sponsors accept the
// fields in any column as long as they are separated by a space).
static int defaultWidth(const QString &token, bool *right)
{
    static const QHash<QString, int> w = {
        {"freq", 5}, {"mode", 2}, {"date", 10}, {"time", 4}, {"mycall", 13}, {"call", 13},
        {"rst_s", 3}, {"rst_r", 3}, {"exch_s", 6}, {"exch_r", 6},
    };
    *right = token == "freq";
    return w.value(token, 0);
}

static QString applyTemplate(const QString &tpl, const QHash<QString, QString> &v)
{
    static const QRegularExpression tok(R"(\{(\w+)(?::(>)?(\d+))?\})");
    QString out;
    int last = 0;
    auto it = tok.globalMatch(tpl);
    while (it.hasNext()) {
        const auto m = it.next();
        out += tpl.mid(last, m.capturedStart() - last);
        const QString name = m.captured(1);
        QString val = v.value(name);
        int width;
        bool right;
        if (m.captured(3).isEmpty()) {
            width = defaultWidth(name, &right);
        } else {
            width = m.captured(3).toInt();
            right = m.captured(2) == ">";
        }
        if (width > 0)
            val = right ? val.rightJustified(width, ' ') : val.leftJustified(width, ' ');
        out += val;
        last = m.capturedEnd();
    }
    out += tpl.mid(last);
    // only the spaces at the end: the leading spaces of a right-aligned frequency are columns
    while (out.endsWith(' '))
        out.chop(1);
    return out;
}

bool write(const QString &path, const ContestInfo &c, const ContestRules &r, const QVector<Qso> &qsos,
           qint64 claimedScore, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        if (error) *error = f.errorString();
        return false;
    }
    QTextStream out(&f);
    QSettings s;

    // header tags in order, each tag once: the fields chosen by the operator (cabrillo.fields),
    // then the fixed tags of the contest (cabrillo.header, they win, e.g. CATEGORY-MODE).
    // Station tags (CALLSIGN, CLAIMED-SCORE, GRID-LOCATOR, OPERATORS, NAME, ADDRESS, EMAIL)
    // are always written by qTLF.
    QStringList order;
    QHash<QString, QString> tags;
    auto set = [&](const QString &tag, const QString &value) {
        const QString t = tag.trimmed().toUpper();
        if (t.isEmpty())
            return;
        if (!tags.contains(t))
            order << t;
        tags.insert(t, value);
    };
    for (const CabrilloFieldDef &f : r.cabrilloFields)
        set(f.tag, c.fields.value(f.tag, f.defaultValue).toString());
    for (const auto &h : r.cabrilloHeader)
        set(h.first, h.second);

    out << "START-OF-LOG: 3.0\n";
    out << "CREATED-BY: qTLF " << QTLF_VERSION << "\n";
    out << "CONTEST: " << r.cabrilloContest << "\n";
    out << "CALLSIGN: " << c.myCall << "\n";
    QString operators = c.myCall;
    for (const QString &t : order) {
        if (t == "OPERATORS") {                       // written below with the station data
            if (!tags.value(t).trimmed().isEmpty())
                operators = tags.value(t).trimmed();
            continue;
        }
        out << t << ": " << tags.value(t) << "\n";
    }
    if (claimedScore >= 0)
        out << "CLAIMED-SCORE: " << claimedScore << "\n";
    if (!s.value("station/locator").toString().isEmpty())
        out << "GRID-LOCATOR: " << s.value("station/locator").toString() << "\n";
    out << "OPERATORS: " << operators << "\n";
    out << "NAME: " << s.value("station/name").toString() << "\n";
    const QStringList address = s.value("station/address").toString().split('\n', Qt::SkipEmptyParts);
    for (const QString &line : address.mid(0, 6))
        out << "ADDRESS: " << line.trimmed() << "\n";
    if (address.isEmpty())
        out << "ADDRESS: \n";
    out << "EMAIL: " << s.value("station/email").toString() << "\n";

    const QString tpl = r.cabrilloQsoTemplate;

    for (const Qso &q : qsos) {
        QString freq;
        if (q.freqKhz > 0)
            freq = QString::number(qRound64(q.freqKhz));
        else if (const BandDef *b = r.band(q.band))
            freq = b->cabrillo;
        const QHash<QString, QString> v = {
            {"freq", freq},
            {"mode", cabMode(q.mode)},
            {"date", q.utc.date().toString("yyyy-MM-dd")},
            {"time", q.utc.time().toString("HHmm")},
            {"mycall", c.myCall},
            {"rst_s", q.rstSent},
            {"exch_s", q.exchSent},
            {"call", q.call},
            {"rst_r", q.rstRcvd},
            {"exch_r", q.exchRcvd},
            {"band", q.band},
        };
        out << "QSO: " << applyTemplate(tpl, v) << "\n";
    }
    out << "END-OF-LOG:\n";
    return true;
}

} // namespace Cabrillo
