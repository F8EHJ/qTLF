#include "UpdateCheck.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSettings>

static QString repository()
{
    const QString r = QSettings().value("updates/repository").toString().trimmed();
    return r.isEmpty() ? QStringLiteral("f8ehj/qTLF") : r;
}

UpdateCheck::UpdateCheck(QObject *parent) : QObject(parent), m_nam(new QNetworkAccessManager(this))
{
}

bool UpdateCheck::enabled()
{
    return QSettings().value("updates/check", true).toBool();
}

void UpdateCheck::setEnabled(bool on)
{
    QSettings().setValue("updates/check", on);
}

QString UpdateCheck::releasesPage()
{
    return QString("https://github.com/%1/releases").arg(repository());
}

int UpdateCheck::compare(const QString &a, const QString &b)
{
    static const QRegularExpression num("\\d+");
    auto parts = [](const QString &s) {
        QList<int> out;
        auto it = num.globalMatch(s);
        while (it.hasNext())
            out << it.next().captured().toInt();
        return out;
    };
    const QList<int> x = parts(a), y = parts(b);
    for (int i = 0; i < qMax(x.size(), y.size()); ++i) {
        const int p = x.value(i), q = y.value(i);
        if (p != q)
            return p < q ? -1 : 1;
    }
    return 0;
}

void UpdateCheck::checkIfDue()
{
    if (!enabled())
        return;
    QSettings s;
    const QDateTime last = QDateTime::fromString(s.value("updates/last_check").toString(), Qt::ISODate);
    if (last.isValid() && last.secsTo(QDateTime::currentDateTimeUtc()) < 20 * 3600) {
        // checked less than a day ago: the last answer again (no network)
        const QString latest = s.value("updates/latest").toString();
        if (!latest.isEmpty() && compare(latest, QTLF_VERSION) > 0)
            emit finished(false, Newer, latest, QUrl(s.value("updates/page").toString()), QString());
        return;
    }
    request(false);
}

void UpdateCheck::checkNow()
{
    request(true);
}

void UpdateCheck::request(bool manual)
{
    if (m_busy)
        return;
    m_busy = true;
    const QString override = qEnvironmentVariable("QTLF_UPDATE_URL");
    QNetworkRequest req(QUrl(override.isEmpty()
                                 ? QString("https://api.github.com/repos/%1/releases/latest").arg(repository())
                                 : override));
    req.setHeader(QNetworkRequest::UserAgentHeader, QString("qTLF/%1").arg(QTLF_VERSION));   // required by GitHub
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setTransferTimeout(15000);
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, manual] {
        reply->deleteLater();
        m_busy = false;
        const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (http == 404) {                                   // no release published yet
            emit finished(manual, NoRelease, QString(), QUrl(releasesPage()), QString());
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            emit finished(manual, Failed, QString(), QUrl(releasesPage()), reply->errorString());
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(reply->readAll()).object();
        const QString tag = o["tag_name"].toString().trimmed();
        if (tag.isEmpty()) {
            emit finished(manual, Failed, QString(), QUrl(releasesPage()), tr("unexpected answer from GitHub"));
            return;
        }
        const QString version = tag.startsWith('v', Qt::CaseInsensitive) ? tag.mid(1) : tag;
        const QUrl page(o["html_url"].toString(releasesPage()));
        QSettings s;
        s.setValue("updates/last_check", QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
        s.setValue("updates/latest", version);
        s.setValue("updates/page", page.toString());
        emit finished(manual, compare(version, QTLF_VERSION) > 0 ? Newer : UpToDate, version, page, QString());
    });
}
