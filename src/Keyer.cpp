#include "Keyer.h"

#include "CwConfig.h"
#include "SerialPort.h"
#include "TrxConfig.h"
#ifdef QTLF_HAVE_HAMLIB
#  include "HamlibTrx.h"
#endif

#include <QHash>
#include <QHostAddress>
#include <QHostInfo>
#include <QMetaObject>
#include <QRegularExpression>
#include <QUdpSocket>

#include <cmath>

#ifdef _WIN32
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <mmsystem.h>     // timeBeginPeriod (winmm)
#else
#  include <pthread.h>
#  include <sched.h>
#endif

using Clock = std::chrono::steady_clock;

Keyer *Keyer::create(const CwConfig &cfg, QObject *parent)
{
    const Morse::Timing t = cfg.timing(cfg.defaultSpeed);
    if (cfg.keyerType == "cwdaemon")
        return new CwDaemonKeyer(cfg.address, cfg.port, cfg.initHex, cfg.weight, parent);
    if (cfg.keyerType == "winkeyer")
        return new WinKeyer(cfg.serialPort, t, parent);
    if (cfg.keyerType == "serial")
        return new SerialKeyer(cfg.useTrxPort ? QString() : cfg.serialPort, cfg.keyLine, t, parent);
    return nullptr;
}

// ===================================================================== cwdaemon

CwDaemonKeyer::CwDaemonKeyer(const QString &address, int port, const QString &initHex, int weight, QObject *parent)
    : Keyer(parent), m_address(address), m_port(port), m_initHex(initHex), m_weight(weight),
      m_socket(new QUdpSocket(this))
{
}

// "1B 30", "1b30", "0x1B,0x30" -> bytes
QByteArray CwDaemonKeyer::parseHex(const QString &hex, bool *ok)
{
    QString h = hex;
    h.remove(QRegularExpression("0[xX]"));
    h.remove(QRegularExpression("[\\s,;:]"));
    const bool valid = h.size() % 2 == 0 && QRegularExpression("^[0-9A-Fa-f]*$").match(h).hasMatch();
    if (ok) *ok = valid;
    return valid ? QByteArray::fromHex(h.toLatin1()) : QByteArray();
}

bool CwDaemonKeyer::start(QString *err)
{
    QHostAddress addr;
    if (!addr.setAddress(m_address)) {
        const QHostInfo info = QHostInfo::fromName(m_address);
        // prefer IPv4 (cwdaemon listens on IPv4)
        for (const QHostAddress &a : info.addresses())
            if (a.protocol() == QAbstractSocket::IPv4Protocol) { addr = a; break; }
        if (addr.isNull() && !info.addresses().isEmpty())
            addr = info.addresses().first();
    }
    if (addr.isNull()) {
        if (err) *err = tr("Cannot resolve keyer address '%1'").arg(m_address);
        return false;
    }
    m_address = addr.toString();
    m_socket->connectToHost(addr, quint16(m_port));   // UDP: only fixes the destination
    if (!m_initHex.trimmed().isEmpty()) {
        bool ok = false;
        const QByteArray init = parseHex(m_initHex, &ok);
        if (!ok) {
            if (err) *err = tr("Invalid init hex string '%1'").arg(m_initHex);
            return false;
        }
        send(init);
    }
    if (m_weight != 0)
        send("\x1b" "7" + QByteArray::number(qBound(-50, m_weight, 50)));
    return true;
}

void CwDaemonKeyer::send(const QByteArray &datagram)
{
    if (datagram.isEmpty())
        return;
    if (m_socket->write(datagram) < 0)
        emit error(tr("Keyer: %1").arg(m_socket->errorString()));
}

void CwDaemonKeyer::sendText(const QString &text)
{
    // cwdaemon plays letters, digits, punctuation and the prosign characters * = < ( ! & >
    // itself, and its + / - change the speed by 2 wpm (the qTLF macros). Old ^ / ~ become + / -
    // (cwdaemon: ^ = "reply when done" and cuts the text, ~ = half space).
    QString t = text.toUpper();
    t.replace('^', '+').replace('~', '-');
    send(t.toLatin1());
}

void CwDaemonKeyer::setSpeed(int wpm)
{
    send("\x1b" "2" + QByteArray::number(qBound(4, wpm, 60)));
}

void CwDaemonKeyer::stop()
{
    send("\x1b" "4");
}

QString CwDaemonKeyer::description() const
{
    return QString("cwdaemon %1:%2").arg(m_address).arg(m_port);
}

// ===================================================================== keyer threads

// Best effort: the keyer threads get the highest priority the system allows without rights
// (Windows: time critical + 1 ms timer resolution; Linux: SCHED_FIFO if permitted).
static void raiseThreadPriority()
{
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
#else
    sched_param p{};
    p.sched_priority = sched_get_priority_min(SCHED_FIFO) + 10;
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &p);   // fails silently without CAP_SYS_NICE
#endif
}

// ===================================================================== serial keyer (DTR / RTS)

SerialKeyer::SerialKeyer(const QString &port, const QString &line, const Morse::Timing &timing, QObject *parent)
    : Keyer(parent), m_portName(port.trimmed()), m_line(line == "RTS" ? "RTS" : "DTR"), m_timing(timing)
{
    m_wpm = timing.wpm;
}

SerialKeyer::~SerialKeyer()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_quit = true;
        m_abort = true;
        m_queue.clear();
    }
    m_cv.notify_all();
    if (m_thread.joinable())
        m_thread.join();
    if (m_port) {
        m_port->setDtr(false);
        m_port->setRts(false);
        m_port->close();
    }
}

bool SerialKeyer::start(QString *error)
{
    if (m_portName.isEmpty()) {
#ifdef QTLF_HAVE_HAMLIB
        if (TrxConfig::load().type != "hamlib") {
            if (error) *error = tr("the keyer uses the TRX port, but TRX control (Hamlib) is off — "
                                   "Configuration › TRX control");
            return false;
        }
#else
        if (error) *error = tr("keying on the TRX port needs Hamlib (this build has no TRX control)");
        return false;
#endif
    } else {
        m_port = std::make_unique<SerialPort>();
        QString err;
        if (!m_port->open(m_portName, 0, false, &err)) {
            if (error) *error = err;
            m_port.reset();
            return false;
        }
        const bool ok = m_line == "DTR" ? m_port->setDtr(false) : m_port->setRts(false);
        if (!ok) {
            if (error) *error = tr("%1 cannot be switched on %2: %3").arg(m_line, m_portName, m_port->lastError());
            m_port.reset();
            return false;
        }
        (m_line == "DTR" ? m_port->setRts(false) : m_port->setDtr(false));   // other line off too
    }
    m_thread = std::thread([this] { run(); });
    return true;
}

void SerialKeyer::sendText(const QString &text)
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_queue.push_back(text.toUpper());
    }
    m_cv.notify_all();
}

void SerialKeyer::setSpeed(int wpm)
{
    m_wpm = qBound(4, wpm, 60);
}

void SerialKeyer::stop()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_queue.clear();
        m_abort = true;
    }
    m_cv.notify_all();
}

QString SerialKeyer::description() const
{
    return m_portName.isEmpty() ? tr("%1 of the TRX port").arg(m_line) : QString("%1 %2").arg(m_line, m_portName);
}

void SerialKeyer::reportError(const QString &message)
{
    QMetaObject::invokeMethod(this, [this, message] { emit error(tr("Keyer: %1").arg(message)); }, Qt::QueuedConnection);
}

bool SerialKeyer::key(bool down)
{
    if (down == m_keyDown)
        return true;
    QString err;
    bool ok;
    if (m_port) {
        ok = m_line == "DTR" ? m_port->setDtr(down) : m_port->setRts(down);
        if (!ok) err = m_port->lastError();
    } else {
#ifdef QTLF_HAVE_HAMLIB
        ok = HamlibTrx::cwKey(down, &err);
#else
        ok = false;
#endif
    }
    if (ok) {
        m_keyDown = down;
        m_lastError.clear();
    } else if (err != m_lastError) {      // once, not at every element
        m_lastError = err;
        reportError(err);
    }
    return ok;
}

// Sleeps until t: system sleep while more than 2 ms remain, then yields (sub-millisecond
// accuracy). Returns false as soon as the message is aborted.
bool SerialKeyer::waitUntil(Clock::time_point t)
{
    using namespace std::chrono;
    for (;;) {
        if (m_abort || m_quit)
            return false;
        const auto now = Clock::now();
        if (now >= t)
            return true;
        const auto left = t - now;
        if (left > milliseconds(3))
            std::this_thread::sleep_for(std::min<Clock::duration>(left - milliseconds(2), milliseconds(5)));
        else
            std::this_thread::yield();
    }
}

void SerialKeyer::run()
{
    raiseThreadPriority();
#ifdef _WIN32
    timeBeginPeriod(1);
#endif
    using namespace std::chrono;
    for (;;) {
        QString text;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_cv.wait(lock, [this] { return m_quit || !m_queue.empty(); });
            if (m_quit)
                break;
            text = m_queue.front();
            m_queue.pop_front();
            m_abort = false;
        }
#ifdef QTLF_HAVE_HAMLIB
        if (!m_port)
            HamlibTrx::cwActive(true);        // pauses the CAT polling, waits for a poll in progress
#endif
        int delta = 0;                         // + / - in this message
        auto t = Clock::now();
        bool ok = true;
        for (const QChar c : text) {
            if (!ok || m_abort || m_quit)
                break;
            int d = 0;
            if (Morse::isSpeedMacro(c, &d)) {
                delta += d;
                continue;
            }
            Morse::Timing tm = m_timing;
            tm.wpm = qBound(4, m_wpm.load() + delta, 60);
            const double dot = tm.dotMs();
            auto after = [&](double ms) { t += duration_cast<Clock::duration>(duration<double, std::milli>(ms)); };
            if (c == ' ') {                    // word space = the letter space already done + the rest
                after(std::max(0.0, tm.wordSpace - tm.letterSpace) * dot);
                if (!waitUntil(t)) break;
                continue;
            }
            const QString code = Morse::code(c);
            const double w = dot * tm.weight / 100.0;
            for (int i = 0; i < code.size() && ok; ++i) {
                const double mark = (code[i] == '.' ? 1.0 : tm.dashRatio) * dot + w;
                const double space = (i + 1 < code.size() ? tm.elementSpace : tm.letterSpace) * dot - w;
                if (!(ok = key(true)))
                    break;
                after(std::max(1.0, mark));
                if (!waitUntil(t)) break;
                if (!(ok = key(false)))
                    break;
                after(std::max(0.0, space));
                if (!waitUntil(t)) break;
            }
        }
        key(false);                            // always key up (end, abort or error)
#ifdef QTLF_HAVE_HAMLIB
        if (!m_port)
            HamlibTrx::cwActive(false);
#endif
    }
    key(false);
#ifdef _WIN32
    timeEndPeriod(1);
#endif
}

// ===================================================================== WinKeyer (K1EL)

WinKeyer::WinKeyer(const QString &port, const Morse::Timing &timing, QObject *parent)
    : Keyer(parent), m_portName(port.trimmed()), m_timing(timing)
{
    m_wpm = timing.wpm;
}

WinKeyer::~WinKeyer()
{
    m_quit = true;
    m_cv.notify_all();
    if (m_thread.joinable())
        m_thread.join();
    if (m_port)
        m_port->close();
}

static char wkByte(int v) { return char(quint8(v)); }

bool WinKeyer::start(QString *error)
{
    m_port = std::make_unique<SerialPort>();
    QString err;
    if (!m_port->open(m_portName, 1200, true, &err)) {      // 1200 baud, 8 bits, no parity, 2 stop bits
        if (error) *error = err;
        m_port.reset();
        return false;
    }
    m_port->setDtr(true);       // some interfaces take their supply from DTR
    m_port->setRts(false);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    char buf[32];
    if (const QByteArray logPath = qgetenv("QTLF_WINKEYER_LOG"); !logPath.isEmpty())
        m_log = std::fopen(logPath.constData(), "a");      // diagnostic: every byte sent / received
    writePort(QByteArray("\x13\x13\x13", 3));            // null commands: resynchronise
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    while (m_port->read(buf, sizeof buf, 10) > 0) {}
    writePort(QByteArray("\x00\x02", 2));                 // admin: host open -> version byte
    const auto until = Clock::now() + std::chrono::milliseconds(1500);
    while (Clock::now() < until && !m_version) {
        const int n = m_port->read(buf, 1, 100);
        if (n < 0)
            break;
        if (n == 1) {
            m_version = quint8(buf[0]);
            logBytes("RX", buf, 1);
        }
    }
    if (!m_version) {
        if (error) *error = tr("no answer from a WinKeyer on %1 (wrong port? WinKeyer not connected?)").arg(m_portName);
        m_port.reset();
        return false;
    }
    // weighting 10..90 (50 = normal) and dit/dah ratio 33..66 (50 = 1:3) only when they differ
    // from the defaults (some WinKey implementations, e.g. RigExpert TI-5000, misbehave with
    // them), then the speed
    QByteArray init;
    if (m_timing.weight != 0) {
        init += wkByte(0x03);
        init += wkByte(qBound(10, int(std::lround(50 + m_timing.weight * 0.8)), 90));
    }
    if (std::abs(m_timing.dashRatio - 3.0) > 0.05) {
        init += wkByte(0x17);
        init += wkByte(qBound(33, int(std::lround(50.0 * m_timing.dashRatio / 3.0)), 66));
    }
    init += wkByte(0x02); init += wkByte(qBound(5, m_wpm.load(), 99));
    writePort(init);
    m_thread = std::thread([this] { run(); });
    return true;
}

QByteArray WinKeyer::encode(const QString &text, int wpm)
{
    // Punctuation and prosigns are sent as two merged letters (0x1B), which every WinKey
    // implementation knows (the RigExpert TI-5000 does not play all the ASCII punctuation).
    static const QHash<QChar, QByteArray> merged = {
        {'*', "AR"}, {'<', "SK"}, {'!', "SN"}, {'&', "AS"}, {'>', "BK"},
        {'=', "BT"}, {'/', "DN"}, {'?', "UD"}, {'.', "RK"}, {',', "GW"},
        {'\'', "WG"}, {':', "OS"}, {';', "KR"}, {'(', "KN"}, {')', "KK"}, {'"', "RR"}, {'@', "AC"},
        {'_', "UK"}};
    static const QString plain = QStringLiteral("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ");
    QByteArray out;
    int speed = wpm;
    bool speedChanged = false;
    for (QChar c : text.toUpper()) {
        int d = 0;
        if (Morse::isSpeedMacro(c, &d)) {
            speed = qBound(5, speed + d, 99);
            out += wkByte(0x1C);                 // buffered speed change
            out += wkByte(speed);
            speedChanged = true;
            continue;
        }
        if (merged.contains(c)) {
            out += wkByte(0x1B);                 // merge the next two letters
            out += merged.value(c);
            continue;
        }
        if (c.decompositionTag() == QChar::Canonical)
            c = c.decomposition().at(0);          // É -> E
        if (plain.contains(c))
            out += char(c.toLatin1());
    }
    // back to the normal speed: "cancel buffered speed change" (buffered, played after the text).
    // A 0x1C would stay in force and hide every later speed change (0x02: PgUp / PgDn, mouse).
    if (speedChanged)
        out += wkByte(0x1E);
    return out;
}

void WinKeyer::sendText(const QString &text)
{
    QByteArray b = encode(text, m_wpm);
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_restoreSpeed) {                        // a message stopped during a ^ / ~ part: its 0x1E
        b.prepend(wkByte(0x1E));                 // was cleared with the buffer, cancel the speed now
        m_restoreSpeed = false;
    }
    if (b.contains(char(0x1C)))
        m_speedActive = true;                    // until the WinKeyer reports "not busy" (run())
    m_text += b;
}

void WinKeyer::setSpeed(int wpm)
{
    m_wpm = qBound(5, wpm, 99);
    std::lock_guard<std::mutex> lock(m_mutex);
    m_urgent += wkByte(0x02);
    m_urgent += wkByte(m_wpm);
}

void WinKeyer::stop()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_text.clear();
    // only "clear buffer" (0x0A): it stops the sending at once and releases the key. Nothing is
    // sent right after it (the RigExpert TI-5000 kept the key down when other commands followed);
    // the buffered speed of a ^ / ~ message is cancelled (0x1E) at the start of the next message.
    m_urgent += wkByte(0x0A);
    if (m_speedActive)
        m_restoreSpeed = true;
}

QString WinKeyer::description() const
{
    return QString("WinKeyer %1 %2").arg(m_version >= 30 ? "3" : "2", m_portName);
}

void WinKeyer::reportError(const QString &message)
{
    QMetaObject::invokeMethod(this, [this, message] { emit error(tr("WinKeyer: %1").arg(message)); }, Qt::QueuedConnection);
}

void WinKeyer::run()
{
    raiseThreadPriority();
    bool xoff = false, failed = false;
    char buf[64];
    while (!m_quit) {
        QByteArray urgent, chunk;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            urgent.swap(m_urgent);
            if (!xoff && !m_text.isEmpty()) {
                chunk = m_text.left(16);             // the WinKeyer buffer holds 128 bytes
                m_text.remove(0, chunk.size());
            }
        }
        if ((!urgent.isEmpty() && !writePort(urgent)) || (!chunk.isEmpty() && !writePort(chunk))) {
            if (!failed) reportError(m_port->lastError());
            failed = true;
        }
        const int n = m_port->read(buf, sizeof buf, 10);
        if (n > 0)
            logBytes("RX", buf, n);
        if (n < 0) {
            if (!failed) reportError(m_port->lastError());
            failed = true;
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }
        for (int i = 0; i < n; ++i) {
            const quint8 b = quint8(buf[i]);
            if ((b & 0xC0) == 0xC0) {
                xoff = b & 0x01;                   // status byte: bit 0 = buffer 2/3 full, bit 2 = busy
                if (!(b & 0x04)) {
                    std::lock_guard<std::mutex> lock(m_mutex);
                    if (m_text.isEmpty())
                        m_speedActive = false;     // message played to the end: speed restored by it
                }
            }
            // 0x80..0xBF = speed pot, other bytes = echo: ignored
        }
    }
    writePort(QByteArray("\x0A\x00\x03", 3));            // clear buffer, admin: host close
    if (m_log) {
        std::fclose(m_log);
        m_log = nullptr;
    }
}

bool WinKeyer::writePort(const QByteArray &b)
{
    logBytes("TX", b.constData(), int(b.size()));
    return m_port->write(b.constData(), int(b.size())) >= 0;
}

void WinKeyer::logBytes(const char *dir, const char *data, int n)
{
    if (!m_log || n <= 0)
        return;
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
    std::fprintf(m_log, "%lld %s", static_cast<long long>(ms), dir);
    for (int i = 0; i < n; ++i)
        std::fprintf(m_log, " %02X", unsigned(quint8(data[i])));
    std::fprintf(m_log, "\n");
    std::fflush(m_log);
}
