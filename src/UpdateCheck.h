#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

class QNetworkAccessManager;

// Is there a newer qTLF? Reads the latest GitHub release of the project
// (https://api.github.com/repos/<repository>/releases/latest, field "tag_name", e.g. "v0.13.0")
// and compares it with QTLF_VERSION. Nothing is downloaded or installed: qTLF only tells.
//
// INI [updates]: check (bool, default true), last_check (ISO UTC), latest / page (last answer),
// repository (default "f8ehj/qTLF", for a fork). QTLF_UPDATE_URL=<url> replaces the API address
// (tests).
class UpdateCheck : public QObject
{
    Q_OBJECT
public:
    enum Status { Newer, UpToDate, NoRelease, Failed };

    explicit UpdateCheck(QObject *parent = nullptr);

    static bool enabled();
    static void setEnabled(bool on);
    static QString releasesPage();                       // https://github.com/<repository>/releases
    // -1 / 0 / 1 like strcmp, on numbers: "0.12.0" < "0.12.1" < "v1.0" ("v" and suffixes ignored)
    static int compare(const QString &a, const QString &b);

    // at start-up: asks GitHub at most once a day (if enabled); between two checks the last answer
    // is used again, so a "new version" notice stays visible
    void checkIfDue();
    // Help › Check for updates: always asks, the answer is shown to the operator
    void checkNow();

signals:
    void finished(bool manual, UpdateCheck::Status status, const QString &version, const QUrl &page,
                  const QString &error);

private:
    void request(bool manual);
    QNetworkAccessManager *m_nam;
    bool m_busy = false;
};
