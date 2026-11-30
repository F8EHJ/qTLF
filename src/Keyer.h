#pragma once

#include "Morse.h"

#include <QObject>
#include <QString>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

class QUdpSocket;
class SerialPort;
struct CwConfig;

// Abstract CW keyer. One implementation per backend. Create through Keyer::create().
//   cwdaemon  UDP to cwdaemon (Linux), which keys the rig
//   winkeyer  K1EL WinKeyer 2 / 3 (WKUSB, WKmini…) on a serial port, keys the rig itself
//   serial    qTLF builds the Morse itself and keys the DTR or RTS line of a serial port —
//             a dedicated (USB) serial port, or the TRX port already opened by Hamlib
//             (IC-7300 & co: "USB Keying (CW)" = DTR on the CAT USB port)
// Texts are macro-expanded (CwConfig::expandText) and in capitals.
class Keyer : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    ~Keyer() override = default;

    static Keyer *create(const CwConfig &cfg, QObject *parent);   // nullptr for "none"
    static QStringList types() { return {"none", "cwdaemon", "winkeyer", "serial"}; }

    virtual bool start(QString *error) = 0;
    virtual void sendText(const QString &text) = 0;   // queued after the message being sent
    virtual void setSpeed(int wpm) = 0;
    virtual void stop() = 0;                          // abort the message being sent (and the queue)
    virtual QString description() const = 0;

signals:
    void error(const QString &message);
};

// cwdaemon client: one UDP datagram per message to address:port.
// Escape codes used (doc/specifications/escape_codes.txt of cwdaemon):
//   <ESC>"2"<wpm>   set speed (4..60)     <ESC>"7"<weight>  weighting (-50..50)     <ESC>"4"  abort
class CwDaemonKeyer : public Keyer
{
    Q_OBJECT
public:
    CwDaemonKeyer(const QString &address, int port, const QString &initHex, int weight, QObject *parent = nullptr);

    bool start(QString *error) override;
    void sendText(const QString &text) override;
    void setSpeed(int wpm) override;
    void stop() override;
    QString description() const override;

    static QByteArray parseHex(const QString &hex, bool *ok = nullptr);

private:
    void send(const QByteArray &datagram);

    QString m_address;
    int m_port;
    QString m_initHex;
    int m_weight;
    QUdpSocket *m_socket;
};

// Serial keyer: Morse timing done by qTLF in its own high-priority thread, the key line (DTR or
// RTS) switched at the exact times (absolute schedule: a late switch never shifts the following
// elements). Key down = line ON.
class SerialKeyer : public Keyer
{
    Q_OBJECT
public:
    // port empty = the TRX port, through Hamlib (HamlibTrx::cwKey)
    SerialKeyer(const QString &port, const QString &line, const Morse::Timing &timing, QObject *parent = nullptr);
    ~SerialKeyer() override;

    bool start(QString *error) override;
    void sendText(const QString &text) override;
    void setSpeed(int wpm) override;
    void stop() override;
    QString description() const override;

private:
    void run();                                  // keyer thread
    bool key(bool down);                         // keyer thread
    bool waitUntil(std::chrono::steady_clock::time_point t);   // false = aborted
    void reportError(const QString &message);

    QString m_portName, m_line;
    Morse::Timing m_timing;
    std::unique_ptr<SerialPort> m_port;          // nullptr = TRX port
    std::atomic<int> m_wpm{20};
    std::atomic<bool> m_abort{false}, m_quit{false};
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::deque<QString> m_queue;
    std::thread m_thread;
    bool m_keyDown = false;
    QString m_lastError;
};

// K1EL WinKeyer (WK2 / WK3) host mode, 1200 baud 8N2. The WinKeyer does the timing; qTLF sends
// the text, the speed (0x02), the weighting (0x03) and dit/dah ratio (0x17) when not default,
// buffered speed changes (0x1C, cancelled by 0x1E at the end of the message) for ^ ~, punctuation and prosigns as merged letters (0x1B), and
// only "clear buffer" (0x0A) to stop. QTLF_WINKEYER_LOG=<file> logs every byte (diagnostic).
// All the serial I/O runs in a worker thread, with the WinKeyer's XOFF flow control.
class WinKeyer : public Keyer
{
    Q_OBJECT
public:
    WinKeyer(const QString &port, const Morse::Timing &timing, QObject *parent = nullptr);
    ~WinKeyer() override;

    bool start(QString *error) override;
    void sendText(const QString &text) override;
    void setSpeed(int wpm) override;
    void stop() override;
    QString description() const override;

    static QByteArray encode(const QString &text, int wpm);   // text -> WinKeyer bytes

private:
    void run();
    void reportError(const QString &message);
    bool writePort(const QByteArray &bytes);
    void logBytes(const char *dir, const char *data, int n);   // QTLF_WINKEYER_LOG=<file>

    QString m_portName;
    Morse::Timing m_timing;
    std::unique_ptr<SerialPort> m_port;
    std::FILE *m_log = nullptr;
    bool m_speedActive = false;    // a message with ^ / ~ is being played
    bool m_restoreSpeed = false;   // stopped during it: the next message starts with the normal speed
    int m_version = 0;
    std::atomic<int> m_wpm{20};
    std::atomic<bool> m_quit{false};
    std::mutex m_mutex;
    QByteArray m_urgent;     // commands sent first (speed, clear buffer)
    QByteArray m_text;       // buffered text, sent while the WinKeyer is not in XOFF
    std::condition_variable m_cv;
    std::thread m_thread;
};
