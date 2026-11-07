#pragma once

#include <QString>
#include <QStringList>

// Minimal serial port (Windows COMx / Linux /dev/tty*), without Qt Serial Port:
// raw 8-bit data, no flow control, direct control of the DTR and RTS lines.
// Every function can be called from any thread (one thread at a time).
class SerialPort
{
public:
    SerialPort() = default;
    ~SerialPort() { close(); }
    SerialPort(const SerialPort &) = delete;
    SerialPort &operator=(const SerialPort &) = delete;

    // baud = 0: the line settings are not changed (only DTR / RTS are used)
    bool open(const QString &name, int baud, bool twoStopBits, QString *error);
    void close();
    bool isOpen() const;
    const QString &name() const { return m_name; }

    bool setDtr(bool on);
    bool setRts(bool on);
    int write(const char *data, int size);          // bytes written, -1 on error
    int read(char *data, int max, int timeoutMs);   // bytes read (0 = timeout), -1 on error
    QString lastError() const { return m_error; }

    // ports present on this computer (Windows: registry SERIALCOMM; Linux: by-id, ttyUSB, ttyACM, ttyS0-3)
    static QStringList available();

private:
    QString m_name, m_error;
#ifdef _WIN32
    void *m_handle = nullptr;       // HANDLE
#else
    int m_fd = -1;
#endif
};
