#pragma once

#include <QCryptographicHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QSaveFile>
#include <QStringList>
#include <QUrl>
#include <QVariantList>

#include <memory>

class QNetworkReply;

// Sucht auf Wunsch nach einer neuen Version und installiert sie. Maßgeblich ist die neueste
// Veröffentlichung (Release) auf GitHub, an der das Installationsprogramm hängt.
//
// Installiert wird nur, was genau der Prüfsumme entspricht, die GitHub zu der Datei nennt.
class UpdateModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(bool searching READ searching NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed) // Ergebnis des letzten Schritts
    Q_PROPERTY(QString newVersion READ newVersion NOTIFY changed) // leer = keine bekannt
    // Was in der neuen Version anders ist, solange keine bekannt ist, in dieser.
    Q_PROPERTY(QStringList changes READ changes NOTIFY changed)
    // Alle anderen Versionen, die neueste zuerst, als Liste von { version, changes }.
    Q_PROPERTY(QVariantList history READ history NOTIFY changed)
    Q_PROPERTY(QUrl download READ download NOTIFY changed) // Installationsprogramm dazu
    // Ob das Programm selbst installieren kann; sonst bleibt der Weg über den Browser.
    Q_PROPERTY(bool canInstall READ canInstall NOTIFY changed)
    Q_PROPERTY(bool fetching READ fetching NOTIFY changed)
    Q_PROPERTY(bool ready READ ready NOTIFY changed) // heruntergeladen und geprüft
    Q_PROPERTY(bool failed READ failed NOTIFY changed) // Herunterladen oder Start misslungen
    Q_PROPERTY(qreal progress READ progress NOTIFY progressChanged) // 0 bis 1
    Q_PROPERTY(QString progressText READ progressText NOTIFY progressChanged)

public:
    struct Source
    {
        QUrl latest;       // beschreibt die neueste Veröffentlichung
        QString downloads; // nur von hier darf ein Installationsprogramm kommen
    };

    // folder nimmt das Installationsprogramm auf; leer, wenn das Programm hier nicht selbst
    // installieren kann.
    UpdateModel(const QString &version, const Source &source, const QString &folder,
                QObject *parent = nullptr);

    // changelog ist der Inhalt von CHANGELOG.md.
    void setChangelog(const QString &changelog);
    // Die Punkte zu einer Version, ohne version alle. Jeder steht in einer eigenen Zeile und
    // beginnt mit „- “, eine Version mit „## 1.2.0“.
    static QStringList changesIn(const QString &changelog, const QString &version = {});

    QString version() const { return m_version; }
    QStringList changes() const { return m_newVersion.isEmpty() ? m_changes : m_newChanges; }
    bool searching() const { return m_searching; }
    QString message() const { return m_message; }
    QString newVersion() const { return m_newVersion; }
    QVariantList history() const;
    QUrl download() const { return m_download; }
    bool canInstall() const { return !m_folder.isEmpty() && !m_checksum.isEmpty(); }
    bool fetching() const { return !m_reply.isNull(); }
    bool ready() const { return m_ready; }
    bool failed() const { return m_failed; }
    qreal progress() const { return m_total > 0 ? qreal(m_received) / qreal(m_total) : 0; }
    QString progressText() const;

    Q_INVOKABLE void search();
    // Lädt das Installationsprogramm und prüft es. Danach kommt fetched().
    Q_INVOKABLE void fetch();
    Q_INVOKABLE void cancel();
    // Startet das Installationsprogramm. Es wartet, bis dieses Programm beendet ist, und öffnet
    // danach die neue Version.
    Q_INVOKABLE bool install();

signals:
    void changed();
    void progressChanged();
    void fetched();

private:
    void finish(const QString &message, const QString &newVersion = {}, const QUrl &download = {},
                const QByteArray &checksum = {});
    void read(const QByteArray &answer);
    void store();
    void finishFetch(const QString &error);
    QString installer() const;

    const QString m_version;
    const Source m_source;
    const QString m_folder;
    QNetworkAccessManager m_network;
    bool m_searching = false;
    QString m_message;
    QString m_newVersion;
    QString m_changelog;
    QStringList m_changes;
    QStringList m_newChanges;
    QUrl m_download;
    QByteArray m_checksum; // SHA-256, hexadezimal

    QPointer<QNetworkReply> m_reply; // nur während des Herunterladens
    std::unique_ptr<QSaveFile> m_file;
    QCryptographicHash m_hash{QCryptographicHash::Sha256};
    bool m_ready = false;
    bool m_failed = false;
    bool m_cancelled = false;
    qint64 m_received = 0;
    qint64 m_total = 0;
};
