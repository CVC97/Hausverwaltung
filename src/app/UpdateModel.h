#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>

// Sucht auf Wunsch nach einer neuen Version. Maßgeblich ist die neueste Veröffentlichung
// (Release) auf GitHub, an der das Installationsprogramm hängt.
class UpdateModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(bool searching READ searching NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed) // Ergebnis der Suche
    Q_PROPERTY(QString newVersion READ newVersion NOTIFY changed) // leer = keine bekannt
    Q_PROPERTY(QUrl download READ download NOTIFY changed) // Installationsprogramm dazu

public:
    // source ist die Adresse, unter der GitHub die neueste Veröffentlichung beschreibt.
    UpdateModel(const QString &version, const QUrl &source, QObject *parent = nullptr);

    QString version() const { return m_version; }
    bool searching() const { return m_searching; }
    QString message() const { return m_message; }
    QString newVersion() const { return m_newVersion; }
    QUrl download() const { return m_download; }

    Q_INVOKABLE void search();

signals:
    void changed();

private:
    void finish(const QString &message, const QString &newVersion = {}, const QUrl &download = {});
    void read(const QByteArray &answer);

    const QString m_version;
    const QUrl m_source;
    QNetworkAccessManager m_network;
    bool m_searching = false;
    QString m_message;
    QString m_newVersion;
    QUrl m_download;
};
