#include "SerialPort.h"

#include <QDir>
#include <QFileInfo>
#include <QObject>
#include <QRegularExpression>

#include <algorithm>
#include <vector>

#ifdef _WIN32
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#else
#  include <cerrno>
#  include <cstring>
#  include <fcntl.h>
#  include <poll.h>
#  include <sys/ioctl.h>
#  include <termios.h>
#  include <unistd.h>
#endif

QStringList SerialPort::available()
{
    QStringList ports;
#ifdef _WIN32
    // COM ports present now (the same list as Device Manager › Ports).
    // Read with the Win32 API: the value names ("\Device\Serial0", "\Device\VCP0"…) contain
    // backslashes, which QSettings takes for sub-keys, so it returned an empty list.
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &key) == ERROR_SUCCESS) {
        for (DWORD i = 0;; ++i) {
            wchar_t name[512];
            wchar_t data[256];
            DWORD nameLen = 512, dataLen = sizeof(data), type = 0;
            const LONG r = RegEnumValueW(key, i, name, &nameLen, nullptr, &type,
                                         reinterpret_cast<LPBYTE>(data), &dataLen);
            if (r == ERROR_NO_MORE_ITEMS)
                break;
            if (r != ERROR_SUCCESS || type != REG_SZ)
                continue;
            const QString port = QString::fromWCharArray(data, int(dataLen / sizeof(wchar_t))).remove(QChar(0)).trimmed();
            if (!port.isEmpty() && !ports.contains(port, Qt::CaseInsensitive))
                ports << port;
        }
        RegCloseKey(key);
    }
    // complement: every COMn known to Windows (some virtual port drivers are only here)
    std::vector<wchar_t> buf(65536);
    DWORD n = QueryDosDeviceW(nullptr, buf.data(), DWORD(buf.size()));
    for (const wchar_t *p = buf.data(); n && *p; p += wcslen(p) + 1) {
        const QString dev = QString::fromWCharArray(p);
        static const QRegularExpression com("^COM\\d+$", QRegularExpression::CaseInsensitiveOption);
        if (com.match(dev).hasMatch() && !ports.contains(dev, Qt::CaseInsensitive))
            ports << dev.toUpper();
    }
    std::sort(ports.begin(), ports.end(), [](const QString &a, const QString &b) {
        return a.mid(3).toInt() < b.mid(3).toInt();
    });
#else
    const QDir byId("/dev/serial/by-id");
    for (const QFileInfo &fi : byId.entryInfoList(QDir::System | QDir::Files | QDir::NoDotAndDotDot, QDir::Name))
        ports << fi.absoluteFilePath();
    const QDir dev("/dev");
    for (const QString &n : dev.entryList({"ttyUSB*", "ttyACM*"}, QDir::System, QDir::Name))
        ports << "/dev/" + n;
    for (int i = 0; i < 4; ++i)
        ports << QString("/dev/ttyS%1").arg(i);
#endif
    return ports;
}

#ifdef _WIN32
// ===================================================================== Windows

static QString winError()
{
    const DWORD e = GetLastError();
    wchar_t *buf = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr, e, 0, reinterpret_cast<wchar_t *>(&buf), 0, nullptr);
    QString s = buf ? QString::fromWCharArray(buf).trimmed() : QString("error %1").arg(e);
    LocalFree(buf);
    if (e == ERROR_ACCESS_DENIED)
        s += QObject::tr(" (port used by another program?)");
    return s;
}

bool SerialPort::open(const QString &name, int baud, bool twoStopBits, QString *error)
{
    close();
    m_name = name.trimmed();
    const QString path = m_name.startsWith("\\\\") ? m_name : "\\\\.\\" + m_name;   // COM10 and above
    HANDLE h = CreateFileW(reinterpret_cast<const wchar_t *>(path.utf16()), GENERIC_READ | GENERIC_WRITE, 0,
                           nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        m_error = QString("%1: %2").arg(m_name, winError());
        if (error) *error = m_error;
        return false;
    }
    DCB dcb;
    SecureZeroMemory(&dcb, sizeof dcb);
    dcb.DCBlength = sizeof dcb;
    GetCommState(h, &dcb);
    if (baud > 0) {
        dcb.BaudRate = DWORD(baud);
        dcb.ByteSize = 8;
        dcb.Parity = NOPARITY;
        dcb.StopBits = twoStopBits ? TWOSTOPBITS : ONESTOPBIT;
    }
    dcb.fBinary = TRUE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDsrSensitivity = FALSE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    dcb.fDtrControl = DTR_CONTROL_DISABLE;       // lines driven by setDtr / setRts only
    dcb.fRtsControl = RTS_CONTROL_DISABLE;
    if (!SetCommState(h, &dcb)) {
        m_error = QString("%1: %2").arg(m_name, winError());
        CloseHandle(h);
        if (error) *error = m_error;
        return false;
    }
    COMMTIMEOUTS to = {};
    to.ReadIntervalTimeout = MAXDWORD;           // with the two values below: return as soon as
    to.ReadTotalTimeoutMultiplier = MAXDWORD;    // a byte arrives, or after the constant
    to.ReadTotalTimeoutConstant = 50;
    to.WriteTotalTimeoutConstant = 2000;
    SetCommTimeouts(h, &to);
    PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
    m_handle = h;
    return true;
}

void SerialPort::close()
{
    if (m_handle) {
        CloseHandle(reinterpret_cast<HANDLE>(m_handle));
        m_handle = nullptr;
    }
}

bool SerialPort::isOpen() const { return m_handle != nullptr; }

bool SerialPort::setDtr(bool on)
{
    if (m_handle && EscapeCommFunction(reinterpret_cast<HANDLE>(m_handle), on ? SETDTR : CLRDTR))
        return true;
    m_error = m_handle ? winError() : QObject::tr("port not open");
    return false;
}

bool SerialPort::setRts(bool on)
{
    if (m_handle && EscapeCommFunction(reinterpret_cast<HANDLE>(m_handle), on ? SETRTS : CLRRTS))
        return true;
    m_error = m_handle ? winError() : QObject::tr("port not open");
    return false;
}

int SerialPort::write(const char *data, int size)
{
    DWORD n = 0;
    if (!m_handle || !WriteFile(reinterpret_cast<HANDLE>(m_handle), data, DWORD(size), &n, nullptr)) {
        m_error = m_handle ? winError() : QObject::tr("port not open");
        return -1;
    }
    return int(n);
}

int SerialPort::read(char *data, int max, int timeoutMs)
{
    if (!m_handle)
        return -1;
    COMMTIMEOUTS to = {};
    to.ReadIntervalTimeout = MAXDWORD;
    to.ReadTotalTimeoutMultiplier = MAXDWORD;
    to.ReadTotalTimeoutConstant = DWORD(qMax(1, timeoutMs));
    to.WriteTotalTimeoutConstant = 2000;
    SetCommTimeouts(reinterpret_cast<HANDLE>(m_handle), &to);
    DWORD n = 0;
    if (!ReadFile(reinterpret_cast<HANDLE>(m_handle), data, DWORD(max), &n, nullptr)) {
        m_error = winError();
        return -1;
    }
    return int(n);
}

#else
// ===================================================================== Linux / macOS

static speed_t baudConstant(int baud)
{
    switch (baud) {
    case 1200: return B1200;     case 2400: return B2400;     case 4800: return B4800;
    case 9600: return B9600;     case 19200: return B19200;   case 38400: return B38400;
    case 57600: return B57600;   case 115200: return B115200;
    default: return B9600;
    }
}

bool SerialPort::open(const QString &name, int baud, bool twoStopBits, QString *error)
{
    close();
    m_name = name.trimmed();
    const int fd = ::open(m_name.toLocal8Bit().constData(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) {
        const int e = errno;
        m_error = QString("%1: %2").arg(m_name, QString::fromLocal8Bit(strerror(e)));
        if (e == EACCES)
            m_error += QObject::tr(" — add yourself to the dialout group: sudo usermod -aG dialout $USER, "
                                   "then log out and in again");
        if (error) *error = m_error;
        return false;
    }
    termios tio;
    if (tcgetattr(fd, &tio) == 0) {
        cfmakeraw(&tio);
        tio.c_cflag |= CLOCAL | CREAD;
        tio.c_cflag &= ~tcflag_t(CRTSCTS);
        tio.c_iflag &= ~tcflag_t(IXON | IXOFF | IXANY);
        if (baud > 0) {
            cfsetispeed(&tio, baudConstant(baud));
            cfsetospeed(&tio, baudConstant(baud));
            if (twoStopBits) tio.c_cflag |= CSTOPB;
            else tio.c_cflag &= ~tcflag_t(CSTOPB);
        }
        tio.c_cc[VMIN] = 0;
        tio.c_cc[VTIME] = 0;
        tcsetattr(fd, TCSANOW, &tio);
        tcflush(fd, TCIOFLUSH);
    }
    m_fd = fd;
    return true;
}

void SerialPort::close()
{
    if (m_fd >= 0) {
        ::close(m_fd);
        m_fd = -1;
    }
}

bool SerialPort::isOpen() const { return m_fd >= 0; }

static bool modemLine(int fd, int bit, bool on, QString *err)
{
    if (fd < 0) {
        *err = QObject::tr("port not open");
        return false;
    }
    if (ioctl(fd, on ? TIOCMBIS : TIOCMBIC, &bit) == 0)
        return true;
    *err = QString::fromLocal8Bit(strerror(errno));
    return false;
}

bool SerialPort::setDtr(bool on) { return modemLine(m_fd, TIOCM_DTR, on, &m_error); }
bool SerialPort::setRts(bool on) { return modemLine(m_fd, TIOCM_RTS, on, &m_error); }

int SerialPort::write(const char *data, int size)
{
    if (m_fd < 0)
        return -1;
    int done = 0;
    while (done < size) {
        const ssize_t n = ::write(m_fd, data + done, size_t(size - done));
        if (n > 0) {
            done += int(n);
            continue;
        }
        if (n < 0 && errno != EAGAIN && errno != EINTR) {
            m_error = QString::fromLocal8Bit(strerror(errno));
            return -1;
        }
        pollfd p{m_fd, POLLOUT, 0};
        if (::poll(&p, 1, 2000) <= 0) {
            m_error = QObject::tr("write timeout");
            return done;
        }
    }
    return done;
}

int SerialPort::read(char *data, int max, int timeoutMs)
{
    if (m_fd < 0)
        return -1;
    pollfd p{m_fd, POLLIN, 0};
    const int r = ::poll(&p, 1, timeoutMs);
    if (r < 0)
        return errno == EINTR ? 0 : -1;
    if (r == 0)
        return 0;
    if (p.revents & (POLLERR | POLLHUP | POLLNVAL)) {
        m_error = QObject::tr("port closed (cable unplugged?)");
        return -1;
    }
    const ssize_t n = ::read(m_fd, data, size_t(max));
    if (n < 0)
        return (errno == EAGAIN || errno == EINTR) ? 0 : -1;
    return int(n);
}
#endif
