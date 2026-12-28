#include "BackupModel.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace {

const QString placeKey = u"sicherung/zweiterOrt"_s;
const QString copiedKey = u"sicherung/zuletztKopiert"_s; // Zeit der kopierten Sicherung
const QString snoozeKey = u"sicherung/erinnernAb"_s;

constexpr int maximumRows = 15;

QString timeText(const QDateTime &time)
{
    return time.toString(u"dd.MM.yyyy, HH:mm"_s) + u" Uhr"_s;
}

} // namespace

BackupModel::BackupModel(BackupStore &store, QSettings &settings, QObject *parent)
    : ListModel(parent), m_store(store), m_settings(settings)
{
}

void BackupModel::updateRows()
{
    QList<Row> rows;
    const auto entries = m_store.entries();
    for (const BackupStore::Entry &entry : entries.first(std::min<qsizetype>(entries.size(),
                                                                             maximumRows)))
        rows.append({entry.path, timeText(entry.time), {}, {}});
    setRows(rows);
}

void BackupModel::refresh()
{
    updateRows();
    finish({});
}

void BackupModel::finish(const QString &message, const QString &error)
{
    m_message = message;
    setError(error);
    emit changed();
}

QString BackupModel::lastBackup() const
{
    const auto entries = m_store.entries();
    return entries.isEmpty() ? u"Es gibt noch keine Sicherung."_s
                             : u"Letzte Sicherung: "_s + timeText(entries.constFirst().time);
}

QString BackupModel::secondPlace() const
{
    return QDir::toNativeSeparators(m_settings.value(placeKey).toString());
}

QString BackupModel::secondStatus() const
{
    const QDateTime copied = m_settings.value(copiedKey).toDateTime();
    const QString last = copied.isValid() ? u"Neueste Kopie dort: "_s + timeText(copied)
                                          : u"Dort liegt noch keine Kopie."_s;
    return QDir(m_settings.value(placeKey).toString()).exists()
        ? last
        : last + u"  ·  Zurzeit nicht erreichbar"_s;
}

QString BackupModel::reminder() const
{
    const auto entries = m_store.entries();
    const QDateTime now = QDateTime::currentDateTime();
    if (entries.isEmpty() || m_settings.value(snoozeKey).toDateTime() > now)
        return {};
    if (m_settings.value(placeKey).toString().isEmpty())
        return u"Ihre Daten liegen nur auf diesem Computer. Geht er kaputt, sind sie verloren. "
               u"Empfohlen ist eine Kopie auf einem USB-Stick oder in einem Cloud-Ordner."_s;
    const QDateTime copied = m_settings.value(copiedKey).toDateTime();
    if (!secondPlaceBehind())
        return {};
    return (copied.isValid()
                ? u"Die Kopie Ihrer Daten am zweiten Ort ist vom %1 und nicht mehr aktuell."_s
                      .arg(copied.toString(u"dd.MM.yyyy"_s))
                : u"Am zweiten Ort liegt noch keine Kopie Ihrer Daten."_s)
        + u" Bitte den USB-Stick einstecken oder das Laufwerk verbinden und dann „Jetzt "
          u"sichern“ wählen."_s;
}

bool BackupModel::secondPlaceBehind() const
{
    const auto entries = m_store.entries();
    if (entries.isEmpty() || m_settings.value(placeKey).toString().isEmpty())
        return false;
    const QDateTime copied = m_settings.value(copiedKey).toDateTime();
    return !copied.isValid() || copied < entries.constFirst().time;
}

QString BackupModel::closingProblem()
{
    if (!m_store.createIfChanged())
        return u"Ihre letzten Änderungen konnten nicht gesichert werden.\n\n"_s
            + m_store.errorString();
    copyToSecondPlace();
    updateRows();
    emit changed();
    if (!secondPlaceBehind())
        return {};
    return u"Auf diesem Computer ist alles gesichert, am zweiten Ort (%1) fehlt aber die neueste "
           u"Kopie.\n\nBitte den USB-Stick einstecken oder das Laufwerk verbinden und das Programm "
           u"dann noch einmal beenden."_s.arg(secondPlace());
}

bool BackupModel::copyToSecondPlace()
{
    const QString place = m_settings.value(placeKey).toString();
    if (place.isEmpty())
        return true;
    if (!m_store.copyNewestTo(place))
        return false;
    if (const auto entries = m_store.entries(); !entries.isEmpty())
        m_settings.setValue(copiedKey, entries.constFirst().time);
    return true;
}

void BackupModel::backUpQuietly()
{
    if (!m_store.createIfChanged())
        qWarning() << "Sicherung fehlgeschlagen:" << m_store.errorString();
    copyToSecondPlace(); // nicht erreichbar ist kein Fehler, dafür gibt es die Erinnerung
    updateRows();
    emit changed();
}

void BackupModel::backUpNow()
{
    if (!m_store.create())
        return finish({}, m_store.errorString());
    updateRows();
    if (!copyToSecondPlace())
        return finish(u"Auf diesem Computer gesichert."_s, m_store.errorString());
    finish(secondPlace().isEmpty() ? u"Auf diesem Computer gesichert."_s
                                   : u"Auf diesem Computer und am zweiten Ort gesichert."_s);
}

void BackupModel::chooseSecondPlace(const QUrl &folder)
{
    const QString path = folder.toLocalFile();
    const QString own = QFileInfo(m_store.folder()).absolutePath();
    if (path.isEmpty() || !QDir(path).exists())
        return finish({}, u"Dieser Ordner lässt sich nicht verwenden."_s);
    if (QDir(path) == QDir(own) || QDir(path) == QDir(m_store.folder()))
        return finish({}, u"Dort liegen die Daten schon. Bitte einen Ort auf einem anderen Gerät "
                          u"wählen."_s);
    m_settings.setValue(placeKey, path);
    m_settings.remove(copiedKey);
    m_settings.remove(snoozeKey);
    if (!m_store.createIfChanged() || !copyToSecondPlace())
        return finish({}, m_store.errorString());
    updateRows();
    finish(u"Eingerichtet. Ab jetzt wird jede Sicherung auch dorthin kopiert."_s);
}

void BackupModel::forgetSecondPlace()
{
    m_settings.remove(placeKey);
    m_settings.remove(copiedKey);
    finish(u"Es wird nichts mehr dorthin kopiert. Vorhandene Kopien bleiben erhalten."_s);
}

void BackupModel::remindLater()
{
    m_settings.setValue(snoozeKey, QDate::currentDate().addDays(1).startOfDay());
    emit changed();
}

QUrl BackupModel::suggestedExport() const
{
    const QDir documents(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    return QUrl::fromLocalFile(documents.filePath(
        u"Hausverwaltung-Export %1.sqlite"_s.arg(QDate::currentDate().toString(Qt::ISODate))));
}

void BackupModel::exportTo(const QUrl &file)
{
    QString path = file.toLocalFile();
    if (path.isEmpty())
        return finish({}, u"An diesem Ort lässt sich nicht speichern."_s);
    if (QFileInfo(path).suffix().isEmpty())
        path += u".sqlite"_s;
    if (!m_store.exportTo(path))
        return finish({}, m_store.errorString());
    finish(u"Exportiert nach: "_s + QDir::toNativeSeparators(path));
}

QString BackupModel::restoreText(const QString &path)
{
    const auto content = m_store.describe(path);
    if (!content) {
        finish({}, m_store.errorString());
        return {};
    }
    return u"Die Datei enthält %1. Alle jetzigen Daten werden dadurch ersetzt.\n\nDer jetzige "
           u"Stand wird vorher gesichert, Sie können also wieder zurück."_s
        .arg(*content);
}

bool BackupModel::restore(const QString &path)
{
    if (!m_store.restore(path)) {
        finish({}, m_store.errorString());
        return false;
    }
    updateRows();
    finish(u"Die Daten wurden übernommen."_s);
    return true;
}
