#include "UpdateModel.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QVersionNumber>

using namespace Qt::StringLiterals;

namespace {

// Nur von hier darf ein Installationsprogramm kommen.
const QString downloads = u"https://github.com/CVC97/Hausverwaltung/releases/download/"_s;

QVersionNumber versionOf(QString text)
{
    if (text.startsWith(u'v'))
        text.removeFirst();
    qsizetype end = 0;
    const QVersionNumber version = QVersionNumber::fromString(text, &end);
    return end == text.size() ? version : QVersionNumber(); // „0.3.0-test“ ist keine Version
}

} // namespace

UpdateModel::UpdateModel(const QString &version, const QUrl &source, QObject *parent)
    : QObject(parent), m_version(version), m_source(source)
{
}

void UpdateModel::search()
{
    if (m_searching)
        return;
    m_searching = true;
    m_message = u"Es wird gesucht …"_s;
    emit changed();

    QNetworkRequest request(m_source);
    request.setTransferTimeout(std::chrono::seconds(15));
    request.setHeader(QNetworkRequest::UserAgentHeader, u"Hausverwaltung"_s);
    QNetworkReply *reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError)
            read(reply->readAll());
        else if (reply->error() == QNetworkReply::ContentNotFoundError)
            finish(u"Es ist noch keine neue Version veröffentlicht."_s);
        else
            finish(u"Die Suche hat nicht geklappt. Bitte prüfen Sie die Internetverbindung und "
                   u"versuchen Sie es später noch einmal."_s);
    });
}

void UpdateModel::read(const QByteArray &answer)
{
    const QJsonObject release = QJsonDocument::fromJson(answer).object();
    const QVersionNumber latest = versionOf(release.value("tag_name"_L1).toString());
    if (latest.isNull()) {
        finish(u"Die Antwort auf die Suche ist unverständlich. Bitte versuchen Sie es später "
               u"noch einmal."_s);
        return;
    }
    if (latest <= versionOf(m_version)) {
        finish(u"Sie haben die neueste Version."_s);
        return;
    }
    const QString name = latest.toString();
    const QJsonArray assets = release.value("assets"_L1).toArray();
    for (const QJsonValue &asset : assets) {
        const QString url = asset["browser_download_url"_L1].toString();
        if (url.startsWith(downloads) && url.endsWith(u".exe"_s)) {
            finish(u"Version %1 ist da."_s.arg(name), name, QUrl(url));
            return;
        }
    }
    finish(u"Version %1 ist angekündigt, lässt sich aber noch nicht herunterladen. Bitte "
           u"versuchen Sie es später noch einmal."_s.arg(name));
}

void UpdateModel::finish(const QString &message, const QString &newVersion, const QUrl &download)
{
    m_searching = false;
    m_message = message;
    m_newVersion = newVersion;
    m_download = download;
    emit changed();
}
