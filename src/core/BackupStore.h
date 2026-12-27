#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

#include <optional>

class Database;

// Sichert die Datenbank als Ganzes in eine Datei und holt sie von dort zurück.
//
// Jede Sicherung ist eine eigenständige SQLite-Datei mit Datum und Uhrzeit im Namen. Gelöscht
// werden nur Dateien, die diesem Namensmuster folgen.
class BackupStore
{
public:
    struct Entry
    {
        QString path;
        QDateTime time;
    };

    BackupStore(Database &database, const QString &databaseFile, const QString &folder);

    // Öffnet die Datenbank. Hat sie sich seit der letzten Sicherung geändert oder muss sie
    // umgestellt werden, wird sie vorher gesichert.
    bool open();

    bool create();          // sichert in jedem Fall
    bool createIfChanged(); // sichert nur, wenn es etwas Neues gibt

    // Sicherungen auf diesem Computer, die neueste zuerst.
    QList<Entry> entries() const { return entriesIn(m_folder); }
    QString folder() const { return m_folder; }

    // Speichert den jetzigen Stand in eine beliebige Datei.
    bool exportTo(const QString &path);

    // Kurzer Inhalt einer Sicherung, z. B. „3 Häuser, 35 Wohnungen und 40 Mieter“.
    // std::nullopt, wenn die Datei keine lesbare Sicherung ist.
    std::optional<QString> describe(const QString &path);

    // Ersetzt alle Daten durch die Sicherung. Der jetzige Stand wird vorher gesichert.
    // Schlägt etwas fehl, bleibt alles, wie es war.
    bool restore(const QString &path);

    // Kopiert die neueste Sicherung an einen zweiten Ort. Gibt es ihn gerade nicht (USB-Stick
    // nicht eingesteckt), ist das Ergebnis false.
    bool copyNewestTo(const QString &secondFolder);
    static QList<Entry> entriesAt(const QString &secondFolder);

    QString errorString() const { return m_error; }

private:
    static QList<Entry> entriesIn(const QString &folder);
    // Behält die 30 neuesten Sicherungen, egal wie alt sie sind, davor die letzte jedes Monats.
    // Gezählt wird nach Sicherungen statt nach Tagen, weil das Programm oft monatelang ruht.
    static void thinOut(const QString &folder);
    bool hasContent() const;
    bool changedSinceBackup() const;
    bool writeSnapshot(const QString &path);

    Database &m_database;
    QString m_databaseFile;
    QString m_folder;
    QString m_error;
};
