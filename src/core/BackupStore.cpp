#include "BackupStore.h"

#include "Database.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

const QString timeFormat = u"yyyy-MM-dd HH-mm-ss"_s;
const QString secondSubfolder = u"Hausverwaltung-Sicherungen"_s;

QString countText(int count, const QString &one, const QString &many)
{
    return count == 1 ? u"1 "_s + one : u"%1 %2"_s.arg(count).arg(many);
}

// Kopiert über eine Zwischendatei, damit nie eine halbe Datei unter dem richtigen Namen liegt.
bool copyFile(const QString &from, const QString &to)
{
    const QString temporary = to + u".neu"_s;
    QFile::remove(temporary);
    if (!QFile::copy(from, temporary))
        return false;
    QFile::setPermissions(temporary, QFile::permissions(temporary) | QFile::WriteOwner);
    if ((QFile::exists(to) && !QFile::remove(to)) || !QFile::rename(temporary, to)) {
        QFile::remove(temporary);
        return false;
    }
    return true;
}

} // namespace

BackupStore::BackupStore(Database &database, const QString &databaseFile, const QString &folder)
    : m_database(database), m_databaseFile(databaseFile), m_folder(folder)
{
}

bool BackupStore::open()
{
    // Wurde das Programm mitten im Wiederherstellen beendet, liegen die Daten noch daneben.
    const QString previous = m_databaseFile + u".alt"_s;
    if (!QFile::exists(m_databaseFile) && QFile::exists(previous))
        QFile::rename(previous, m_databaseFile);

    const auto prepare = [this](bool migrationNeeded) {
        return !hasContent() || (!migrationNeeded && !changedSinceBackup()) || create();
    };
    if (!m_database.open(m_databaseFile, prepare)) {
        m_error = m_database.errorString().isEmpty() ? m_error : m_database.errorString();
        return false;
    }
    return true;
}

bool BackupStore::hasContent() const
{
    QSqlQuery query(m_database.connection());
    return query.exec(u"SELECT 1 FROM house LIMIT 1"_s) && query.next();
}

bool BackupStore::changedSinceBackup() const
{
    const QList<Entry> existing = entries();
    return existing.isEmpty()
        || QFileInfo(m_databaseFile).lastModified()
               > QFileInfo(existing.constFirst().path).lastModified();
}

bool BackupStore::createIfChanged()
{
    return !hasContent() || !changedSinceBackup() || create();
}

bool BackupStore::create()
{
    const QDir folder(m_folder);
    if (!folder.mkpath(u"."_s)) {
        m_error = u"Der Ordner für Sicherungen kann nicht angelegt werden: %1"_s
                      .arg(QDir::toNativeSeparators(m_folder));
        return false;
    }
    const QString name = u"Hausverwaltung-Sicherung "_s
        + QDateTime::currentDateTime().toString(timeFormat);
    QString path = folder.filePath(name + u".sqlite"_s);
    for (int number = 2; QFile::exists(path); ++number)
        path = folder.filePath(u"%1 (%2).sqlite"_s.arg(name).arg(number));
    if (!writeSnapshot(path))
        return false;
    thinOut(m_folder);
    return true;
}

bool BackupStore::exportTo(const QString &path)
{
    if (QFileInfo(path) == QFileInfo(m_databaseFile)) {
        m_error = u"Diese Datei benutzt das Programm selbst. Bitte einen anderen Namen wählen."_s;
        return false;
    }
    return writeSnapshot(path);
}

bool BackupStore::writeSnapshot(const QString &path)
{
    // VACUUM INTO schreibt einen in sich stimmigen Stand, auch während das Programm läuft.
    const QString temporary = path + u".neu"_s;
    QFile::remove(temporary);
    QSqlQuery query(m_database.connection());
    query.prepare(u"VACUUM INTO ?"_s);
    query.addBindValue(temporary);
    if (!query.exec()) {
        m_error = u"Die Sicherung konnte nicht geschrieben werden: %1"_s
                      .arg(query.lastError().text());
        QFile::remove(temporary);
        return false;
    }
    query.finish();
    if ((QFile::exists(path) && !QFile::remove(path)) || !QFile::rename(temporary, path)) {
        m_error = u"Die Sicherung konnte nicht gespeichert werden: %1"_s
                      .arg(QDir::toNativeSeparators(path));
        QFile::remove(temporary);
        return false;
    }
    return true;
}

std::optional<QString> BackupStore::describe(const QString &path)
{
    const QString name = QUuid::createUuid().toString();
    std::optional<QString> result;
    m_error = u"Diese Datei ist keine lesbare Sicherung dieses Programms."_s;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(u"QSQLITE"_s, name);
        db.setConnectOptions(u"QSQLITE_OPEN_READONLY"_s);
        db.setDatabaseName(path);
        if (db.open()) {
            QSqlQuery query(db);
            const auto number = [&query](const QString &statement) {
                return query.exec(statement) && query.next() ? query.value(0).toInt() : -1;
            };
            const int version = number(u"PRAGMA user_version"_s);
            const int houses = number(u"SELECT count(*) FROM house"_s);
            const bool intact = query.exec(u"PRAGMA quick_check"_s) && query.next()
                && query.value(0).toString() == u"ok"_s;
            if (version > Database::latestVersion() && houses >= 0) {
                m_error = u"Diese Sicherung stammt aus einer neueren Programmversion. "
                          u"Bitte zuerst das Programm aktualisieren."_s;
            } else if (version > 0 && houses >= 0 && intact) {
                // Die erste Version kannte nur Häuser.
                const int apartments = std::max(0, number(u"SELECT count(*) FROM apartment"_s));
                const int tenants = std::max(0, number(u"SELECT count(*) FROM tenancy"_s));
                result = u"%1, %2 und %3"_s.arg(countText(houses, u"Haus"_s, u"Häuser"_s),
                                                countText(apartments, u"Wohnung"_s, u"Wohnungen"_s),
                                                countText(tenants, u"Mieter"_s, u"Mieter"_s));
                m_error.clear();
            }
            query.finish();
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(name);
    return result;
}

bool BackupStore::restore(const QString &path)
{
    if (!describe(path))
        return false;
    // Lässt sich die jetzige Datenbank nicht öffnen, wird sie unverändert beiseitegelegt.
    const bool usable = m_database.isReady();
    if (usable && hasContent() && !create())
        return false;

    const QString incoming = m_databaseFile + u".import"_s;
    const QString previous = m_databaseFile + u".alt"_s;
    if (!copyFile(path, incoming)) {
        m_error = u"Die Sicherung konnte nicht gelesen werden."_s;
        return false;
    }
    m_database.close();
    const bool hadFile = QFile::exists(m_databaseFile);
    if (hadFile)
        QFile::remove(previous);
    if (hadFile && !QFile::rename(m_databaseFile, previous)) {
        QFile::remove(incoming);
        m_database.open(m_databaseFile);
        m_error = u"Die bisherigen Daten sind gerade gesperrt. Bitte andere Programme schließen "
                  u"und noch einmal versuchen."_s;
        return false;
    }
    if (!QFile::rename(incoming, m_databaseFile) || !m_database.open(m_databaseFile)) {
        const QString reason = m_database.errorString();
        m_database.close();
        QFile::remove(incoming);
        if (hadFile) {
            QFile::remove(m_databaseFile);
            QFile::rename(previous, m_databaseFile);
        }
        m_database.open(m_databaseFile);
        m_error = u"Die Sicherung konnte nicht übernommen werden, es bleibt alles beim Alten. %1"_s
                      .arg(reason).trimmed();
        return false;
    }
    if (usable)
        QFile::remove(previous);
    else if (hadFile)
        QFile::rename(previous, m_databaseFile + u".defekt "_s
                                    + QDateTime::currentDateTime().toString(timeFormat));
    m_error.clear();
    return true;
}

bool BackupStore::copyNewestTo(const QString &secondFolder)
{
    const QList<Entry> own = entries();
    if (own.isEmpty())
        return true;
    // Nur anlegen, wenn der gewählte Ort da ist: Sonst entstünde bei fehlendem USB-Stick ein
    // gleichnamiger Ordner auf diesem Computer.
    const QDir root(secondFolder);
    if (secondFolder.isEmpty() || !root.exists()) {
        m_error = u"Der zweite Ort ist gerade nicht erreichbar."_s;
        return false;
    }
    const QString newest = own.constFirst().path;
    const QString target = root.filePath(secondSubfolder + u'/' + QFileInfo(newest).fileName());
    if (!root.mkpath(secondSubfolder) || (!QFile::exists(target) && !copyFile(newest, target))) {
        m_error = u"Am zweiten Ort kann nicht gespeichert werden."_s;
        return false;
    }
    thinOut(root.filePath(secondSubfolder));
    return true;
}

QList<BackupStore::Entry> BackupStore::entriesAt(const QString &secondFolder)
{
    return secondFolder.isEmpty() ? QList<Entry>()
                                  : entriesIn(QDir(secondFolder).filePath(secondSubfolder));
}

QList<BackupStore::Entry> BackupStore::entriesIn(const QString &folder)
{
    // „Nebenkosten“ hieß das Programm bis Dezember 2026.
    static const QRegularExpression pattern(
        u"^(?:Hausverwaltung|Nebenkosten)-Sicherung ([0-9]{4}-[0-9]{2}-[0-9]{2} [0-9]{2}-[0-9]{2}-[0-9]{2})"
        u"(?: \\(([0-9]+)\\))?\\.sqlite$"_s);
    struct Numbered
    {
        Entry entry;
        int number;
    };
    QList<Numbered> found;
    const QFileInfoList files = QDir(folder).entryInfoList(QDir::Files);
    for (const QFileInfo &file : files) {
        const QRegularExpressionMatch match = pattern.match(file.fileName());
        const QDateTime time = QDateTime::fromString(match.captured(1), timeFormat);
        if (match.hasMatch() && time.isValid())
            found.append({{file.absoluteFilePath(), time}, match.captured(2).toInt()});
    }
    std::sort(found.begin(), found.end(), [](const Numbered &a, const Numbered &b) {
        return a.entry.time != b.entry.time ? a.entry.time > b.entry.time : a.number > b.number;
    });
    QList<Entry> entries;
    for (const Numbered &item : std::as_const(found))
        entries.append(item.entry);
    return entries;
}

void BackupStore::thinOut(const QString &folder)
{
    constexpr qsizetype alwaysKept = 30;
    QSet<QString> months;
    const QList<Entry> all = entriesIn(folder);
    for (qsizetype i = 0; i < all.size(); ++i) {
        const QString month = all.at(i).time.toString(u"yyyy-MM"_s);
        if (i >= alwaysKept && months.contains(month))
            QFile::remove(all.at(i).path);
        months.insert(month);
    }
}
