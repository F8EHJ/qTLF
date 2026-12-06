#include "CwConfig.h"

#include <QCoreApplication>
#include <QHash>
#include <QSettings>

QStringList CwConfig::defaultMessages()
{
    return {
        "CQ de % TEST",         // F1  CQ
        "@ de %",               // F2  S&P call
        "@ ++5NN--#",           // F3  exchange (+ / - = speed +/- 2 wpm, TLF standard)
        "TU 73 %",              // F4  TU
        "@",                    // F5  his call
        "%",                    // F6  my call
        "@ sri qso b4 gl",      // F7  QSO B4
        "AGN",                  // F8
        "",                     // F9
        "QRZ?",                 // F10
        "QRZ?",                 // F11
        "+++TEST %---",         // F12 auto-CQ
        "TU %",                 // 13 CQ_TU_MSG
        "TU 5NN #",             // 14 S&P_TU_MSG
    };
}

QString CwConfig::messageName(int i)
{
    if (i == CqTuMsg) return "CQ_TU_MSG";
    if (i == SpTuMsg) return "S&P_TU_MSG";
    if (i == Greeting) return "$";
    return QString("F%1").arg(i + 1);
}

QString CwConfig::messageHint(int i)
{
    // QT_TRANSLATE_NOOP: marked for the translation files, translated below (context "CwConfig")
    static const char *hints[MessageCount] = {
        QT_TRANSLATE_NOOP("CwConfig", "CQ message"), QT_TRANSLATE_NOOP("CwConfig", "S&P call message"),
        QT_TRANSLATE_NOOP("CwConfig", "Exchange message"), QT_TRANSLATE_NOOP("CwConfig", "TU message"),
        QT_TRANSLATE_NOOP("CwConfig", "Call of the other station"), QT_TRANSLATE_NOOP("CwConfig", "Your call"),
        QT_TRANSLATE_NOOP("CwConfig", "QSO B4 message"), "AGN", "",
        QT_TRANSLATE_NOOP("CwConfig", "QRZ message"), QT_TRANSLATE_NOOP("CwConfig", "QRZ message"),
        QT_TRANSLATE_NOOP("CwConfig", "Auto-CQ message"),
        QT_TRANSLATE_NOOP("CwConfig", "Exchange message in CQ mode (logs the QSO)"),
        QT_TRANSLATE_NOOP("CwConfig", "Exchange message in S&P mode"),
    };
    return hints[i][0] ? QCoreApplication::translate("CwConfig", hints[i]) : QString();
}

CwConfig CwConfig::load()
{
    CwConfig c;
    QSettings s;
    s.beginGroup("keyer");
    c.keyerType = s.value("type", c.keyerType).toString();
    c.address = s.value("address", c.address).toString();
    c.port = s.value("port", c.port).toInt();
    c.initHex = s.value("init_hex", c.initHex).toString();
    c.defaultSpeed = qBound(4, s.value("default_speed", c.defaultSpeed).toInt(), 60);
    c.autoCqMs = qBound(500, s.value("auto_cq_delay_ms", c.autoCqMs).toInt(), 50000);
    c.escStopsTxOnly = s.value("esc_stops_tx_only", c.escStopsTxOnly).toBool();
    c.serialPort = s.value("serial_port", c.serialPort).toString();
    c.keyLine = s.value("key_line", c.keyLine).toString().toUpper() == "RTS" ? "RTS" : "DTR";
    c.useTrxPort = s.value("use_trx_port", c.useTrxPort).toBool();
    c.weight = qBound(-50, s.value("weight", c.weight).toInt(), 50);
    c.dashRatio = qBound(2.0, s.value("dash_ratio", c.dashRatio).toDouble(), 5.0);
    c.elementSpace = qBound(0.5, s.value("element_space", c.elementSpace).toDouble(), 3.0);
    c.letterSpace = qBound(1.0, s.value("letter_space", c.letterSpace).toDouble(), 10.0);
    c.wordSpace = qBound(2.0, s.value("word_space", c.wordSpace).toDouble(), 20.0);
    s.endGroup();
    c.myCall = s.value("station/call").toString();

    const QStringList def = defaultMessages();
    s.beginGroup("cw");
    for (int i = 0; i < MessageCount; ++i)
        c.messages << s.value(QString("message%1").arg(i + 1), def[i]).toString();
    c.greeting = s.value("greeting").toString();
    s.endGroup();
    return c;
}

void CwConfig::save() const
{
    QSettings s;
    s.beginGroup("keyer");
    s.setValue("type", keyerType);
    s.setValue("address", address);
    s.setValue("port", port);
    s.setValue("init_hex", initHex);
    s.setValue("default_speed", defaultSpeed);
    s.remove("change_rst");                     // obsolete option (now always on)
    s.setValue("auto_cq_delay_ms", autoCqMs);
    s.setValue("esc_stops_tx_only", escStopsTxOnly);
    s.setValue("serial_port", serialPort);
    s.setValue("key_line", keyLine);
    s.setValue("use_trx_port", useTrxPort);
    s.setValue("weight", weight);
    s.setValue("dash_ratio", dashRatio);
    s.setValue("element_space", elementSpace);
    s.setValue("letter_space", letterSpace);
    s.setValue("word_space", wordSpace);
    s.endGroup();
    s.beginGroup("cw");
    for (int i = 0; i < MessageCount && i < messages.size(); ++i)
        s.setValue(QString("message%1").arg(i + 1), messages[i]);
    s.setValue("greeting", greeting);
    s.endGroup();
}

QString CwConfig::expandText(const QString &msg, const Fields &f) const
{
    QString out;
    out.reserve(msg.size() + 16);
    for (const QChar ch : msg) {
        switch (ch.unicode()) {
        case '%': out += myCall; break;
        case '@': out += f.call.isEmpty() ? QStringLiteral("?") : f.call; break;
        case '#': out += f.exchSent; break;
        case '[': out += f.rstSent; break;
        case '$': out += greeting; break;
        default: out += ch; break;
        }
    }
    return out.toUpper();
}

QString CwConfig::expand(int index, const Fields &f) const
{
    if (index < 0 || index >= messages.size())
        return QString();
    return expandText(messages[index], f);
}

Morse::Timing CwConfig::timing(int wpm) const
{
    Morse::Timing t;
    t.wpm = wpm;
    t.weight = weight;
    t.dashRatio = dashRatio;
    t.elementSpace = elementSpace;
    t.letterSpace = letterSpace;
    t.wordSpace = wordSpace;
    return t;
}

int CwConfig::durationMs(const QString &text, int wpm) const
{
    return Morse::durationMs(text, timing(wpm));
}

void CwConfig::importMessages(const QMap<int, QString> &m)
{
    while (messages.size() < MessageCount)
        messages << QString();
    for (auto it = m.cbegin(); it != m.cend(); ++it) {
        if (it.key() >= 0 && it.key() < MessageCount)
            messages[it.key()] = it.value();
        else if (it.key() == Greeting)
            greeting = it.value();
    }
}
