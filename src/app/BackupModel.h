#pragma once

#include "BackupStore.h"
#include "ListModel.h"

#include <QUrl>

class QSettings;

// Sicherungen auf diesem Computer als Liste, dazu alles für die Seite „Daten“.
class BackupModel : public ListModel
{
    Q_OBJECT
    Q_PROPERTY(QString message READ message NOTIFY changed) // letzte erledigte Aktion
    Q_PROPERTY(QString lastBackup READ lastBackup NOTIFY changed)
    Q_PROPERTY(QString secondPlace READ secondPlace NOTIFY changed) // leer = nicht gewählt
    Q_PROPERTY(QString secondStatus READ secondStatus NOTIFY changed)
    Q_PROPERTY(QString reminder READ reminder NOTIFY changed) // leer = nichts zu erinnern
    Q_PROPERTY(QUrl folder READ folder CONSTANT)

public:
    // settings merkt sich, was nur diesen Computer betrifft: den zweiten Ort und wann
    // zuletzt dorthin kopiert wurde.
    BackupModel(BackupStore &store, QSettings &settings, QObject *parent = nullptr);

    QString message() const { return m_message; }
    QString lastBackup() const;
    QString secondPlace() const;
    QString secondStatus() const;
    QString reminder() const;
    QUrl folder() const { return QUrl::fromLocalFile(m_store.folder()); }

    // Sichert bei Bedarf und kopiert an den zweiten Ort. Für Programmstart und -ende.
    void backUpQuietly();

    // Sichert vor dem Beenden. Ergebnis: was dabei nicht geklappt hat, sonst leer. Danach wird
    // das Programm womöglich monatelang nicht geöffnet, deshalb darf hier nichts untergehen.
    Q_INVOKABLE QString closingProblem();

    Q_INVOKABLE void refresh(); // Liste neu einlesen, Meldungen löschen
    Q_INVOKABLE void backUpNow();
    Q_INVOKABLE void chooseSecondPlace(const QUrl &folder);
    Q_INVOKABLE void forgetSecondPlace();
    Q_INVOKABLE void remindLater();
    Q_INVOKABLE QUrl suggestedExport() const;
    Q_INVOKABLE void exportTo(const QUrl &file);
    // Text für die Rückfrage vor dem Ersetzen, leer bei einer unbrauchbaren Datei.
    Q_INVOKABLE QString restoreText(const QString &path);
    Q_INVOKABLE bool restore(const QString &path);
    Q_INVOKABLE static QString localPath(const QUrl &url) { return url.toLocalFile(); }

signals:
    void changed();

private:
    void finish(const QString &message, const QString &error = {});
    bool copyToSecondPlace();
    bool secondPlaceBehind() const; // dort fehlt die neueste Sicherung
    void updateRows();

    BackupStore &m_store;
    QSettings &m_settings;
    QString m_message;
};
