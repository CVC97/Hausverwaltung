#include "UpdateModel.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QProcess>
#include <QRegularExpression>
#include <QVersionNumber>

using namespace Qt::StringLiterals;

namespace {

QVersionNumber versionOf(QString text)
{
    if (text.startsWith(u'v'))
        text.removeFirst();
    qsizetype end = 0;
    const QVersionNumber version = QVersionNumber::fromString(text, &end);
    return end == text.size() ? version : QVersionNumber(); // „0.3.0-test“ ist keine Version
}

// GitHub nennt sie als „sha256:…“. Leer, wenn sie fehlt oder anders aussieht.
QByteArray checksumOf(const QString &digest)
{
    static const QRegularExpression pattern(u"^sha256:([0-9a-f]{64})$"_s);
    return pattern.match(digest).captured(1).toLatin1();
}

} // namespace

UpdateModel::UpdateModel(const QString &version, const Source &source, const QString &folder,
                         QObject *parent)
    : QObject(parent), m_version(version), m_source(source), m_folder(folder)
{
}

void UpdateModel::setChangelog(const QString &changelog)
{
    m_changelog = changelog;
    m_changes = changesIn(changelog, m_version);
    emit changed();
}

QVariantList UpdateModel::history() const
{
    QVariantList result;
    const QStringList lines = m_changelog.split(u'\n');
    for (const QString &line : lines) {
        if (!line.startsWith(u"## "_s))
            continue;
        const QString version = line.sliced(3).trimmed();
        // Was schon unter changes steht, nicht noch einmal.
        if (!m_newVersion.isEmpty() || version != m_version)
            result.append(QVariantMap{{u"version"_s, version},
                                      {u"changes"_s, changesIn(m_changelog, version)}});
    }
    return result;
}

QStringList UpdateModel::changesIn(const QString &changelog, const QString &version)
{
    QStringList changes;
    bool inside = version.isEmpty();
    const QStringList lines = changelog.split(u'\n');
    for (const QString &line : lines) {
        const QString text = line.trimmed(); // GitHub liefert auch \r
        if (text.startsWith(u"## "_s))
            inside = version.isEmpty() || text.sliced(3).trimmed() == version;
        else if (inside && text.startsWith(u"- "_s))
            changes << text.sliced(2).trimmed();
    }
    return changes;
}

void UpdateModel::search()
{
    if (m_searching || fetching())
        return;
    m_searching = true;
    m_failed = false;
    m_message = u"Es wird gesucht …"_s;
    emit changed();

    QNetworkRequest request(m_source.latest);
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
    m_newChanges = changesIn(release.value("body"_L1).toString());
    const QJsonArray assets = release.value("assets"_L1).toArray();
    for (const QJsonValue &asset : assets) {
        const QString url = asset["browser_download_url"_L1].toString();
        if (url.startsWith(m_source.downloads) && url.endsWith(u".exe"_s)) {
            finish(u"Version %1 ist da."_s.arg(name), name, QUrl(url),
                   checksumOf(asset["digest"_L1].toString()));
            return;
        }
    }
    finish(u"Version %1 ist angekündigt, lässt sich aber noch nicht herunterladen. Bitte "
           u"versuchen Sie es später noch einmal."_s.arg(name));
}

void UpdateModel::finish(const QString &message, const QString &newVersion, const QUrl &download,
                         const QByteArray &checksum)
{
    m_ready = m_ready && checksum == m_checksum;
    m_checksum = checksum;
    m_searching = false;
    m_message = message;
    m_newVersion = newVersion;
    m_download = download;
    emit changed();
}

QString UpdateModel::installer() const
{
    return QDir(m_folder).filePath(u"Hausverwaltung-Setup.exe"_s);
}

QString UpdateModel::progressText() const
{
    const auto megabytes = [](qint64 bytes) { return QString::number((bytes + 500000) / 1000000); };
    return m_total > 0 ? u"%1 von %2 MB"_s.arg(megabytes(m_received), megabytes(m_total))
                       : QString();
}

void UpdateModel::fetch()
{
    if (!canInstall() || m_searching || fetching())
        return;
    m_ready = false;
    m_failed = false;
    m_cancelled = false;
    m_received = 0;
    m_total = 0;
    m_hash.reset();
    m_message = u"Version %1 wird heruntergeladen …"_s.arg(m_newVersion);
    m_file = std::make_unique<QSaveFile>(installer());
    if (!QDir().mkpath(m_folder) || !m_file->open(QIODevice::WriteOnly)) {
        finishFetch(u"Das Installationsprogramm lässt sich nicht speichern."_s);
        return;
    }

    QNetworkRequest request(m_download);
    request.setTransferTimeout(std::chrono::seconds(30)); // so lange ohne neue Daten
    request.setHeader(QNetworkRequest::UserAgentHeader, u"Hausverwaltung"_s);
    m_reply = m_network.get(request);
    connect(m_reply, &QNetworkReply::readyRead, this, &UpdateModel::store);
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        m_received = received;
        m_total = total;
        emit progressChanged();
    });
    connect(m_reply, &QNetworkReply::finished, this, [this] {
        const bool ok = m_reply->error() == QNetworkReply::NoError;
        if (ok)
            store();
        m_reply->deleteLater();
        m_reply.clear();
        if (m_cancelled)
            finishFetch({});
        else if (!ok)
            finishFetch(u"Das Herunterladen hat nicht geklappt. Bitte prüfen Sie die "
                        u"Internetverbindung."_s);
        else if (m_hash.result().toHex() != m_checksum)
            finishFetch(u"Die heruntergeladene Datei ist beschädigt und wurde verworfen."_s);
        else if (!m_file->setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)
                 || !m_file->commit())
            finishFetch(u"Das Installationsprogramm lässt sich nicht speichern. Vielleicht ist "
                        u"der Speicher voll."_s);
        else {
            m_ready = true;
            m_file.reset();
            m_message = u"Version %1 ist bereit."_s.arg(m_newVersion);
            emit changed();
            emit fetched();
        }
    });
    emit progressChanged();
    emit changed();
}

void UpdateModel::store()
{
    const QByteArray data = m_reply->readAll();
    m_hash.addData(data);
    m_file->write(data); // ein Fehler dabei zeigt sich beim Abschließen der Datei
}

void UpdateModel::cancel()
{
    if (!fetching())
        return;
    m_cancelled = true;
    m_reply->abort();
}

// Ohne Fehlertext wurde abgebrochen. Die halbe Datei verschwindet in beiden Fällen.
void UpdateModel::finishFetch(const QString &error)
{
    m_file.reset();
    m_failed = !error.isEmpty();
    m_message = m_failed ? error + u" Sie arbeiten mit der bisherigen Version weiter."_s
                         : u"Version %1 ist da."_s.arg(m_newVersion);
    emit changed();
}

bool UpdateModel::install()
{
    // Mit /SILENT zeigt das Installationsprogramm nur den Fortschritt und Fehler. update=1
    // wertet installer/setup.iss.in aus.
    if (m_ready
        && QProcess::startDetached(installer(), {u"/SILENT"_s, u"/NORESTART"_s, u"/update=1"_s}))
        return true;
    m_ready = false;
    finishFetch(u"Das Installationsprogramm lässt sich nicht starten."_s);
    return false;
}
