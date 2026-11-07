#pragma once

#include "Morse.h"

#include <QString>
#include <QStringList>

// CW keyer configuration, stored in the qTLF INI file ([keyer] and [cw] groups).
//
// Message macros (expanded by CwConfig::expand):
//   %  my call            @  call field ("?" if empty)
//   #  exchange sent      [  RST sent
//   ^  speed +2 wpm      ~  speed -2 wpm   (every keyer)
// Passed through unchanged, sent by the keyer:
//   * AR   = BT   < SK   ( KN   ! SN   & AS   > BK
//   + and -: cwdaemon = speed +/- 2 wpm (its own codes); WinKeyer and serial keyer = signs .-.-. -....-
struct CwConfig
{
    static constexpr int MessageCount = 14;     // F1..F12, CQ_TU_MSG (13), S&P_TU_MSG (14)
    static constexpr int CqTuMsg = 12;          // index of message 13
    static constexpr int SpTuMsg = 13;          // index of message 14

    QString keyerType = "cwdaemon";             // "none" | "cwdaemon" | "winkeyer" | "serial"
    // cwdaemon (UDP)
    QString address = "localhost";
    int port = 6789;
    QString initHex;                            // e.g. "1B 30" sent once when the keyer starts
    // WinKeyer and serial keyer
#ifdef Q_OS_WIN
    QString serialPort = "COM4";
#else
    QString serialPort = "/dev/ttyUSB1";
#endif
    QString keyLine = "DTR";                    // serial keyer: "DTR" | "RTS"
    bool useTrxPort = false;                    // serial keyer: key the TRX (Hamlib) port itself
    // Morse timing (serial keyer: all; WinKeyer: weight + dash ratio; cwdaemon: weight)
    int weight = 0;                             // -50..50 %
    double dashRatio = 3.0;
    double elementSpace = 1.0, letterSpace = 3.0, wordSpace = 7.0;   // dot units
    int defaultSpeed = 20;                      // wpm
    int autoCqMs = 3000;                        // pause between two auto-CQ calls (500..50000)
    bool escStopsTxOnly = false;                // ESC only stops the CW (TLF ESC_STOPS_TX_ONLY)
    QString myCall;                             // macro %

    QStringList messages;                       // MessageCount entries

    static CwConfig load();
    void save() const;
    static QStringList defaultMessages();
    static QString messageName(int index);      // "F1", ..., "CQ_TU_MSG", "S&P_TU_MSG"
    static QString messageHint(int index);      // "CQ message", ...

    struct Fields {
        QString call, exchSent, rstSent;
    };
    QString expand(int index, const Fields &f) const;
    QString expandText(const QString &msg, const Fields &f) const;

    Morse::Timing timing(int wpm) const;

    // Sending time of an expanded message at the given speed (PARIS timing, speed macros
    // included). Used to time auto-CQ.
    int durationMs(const QString &text, int wpm) const;
};
