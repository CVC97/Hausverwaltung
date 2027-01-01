#include "WaterRepository.h"

#include "Database.h"
#include "Format.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {

QVariant toVariant(const std::optional<qint64> &value)
{
    return value ? QVariant(*value) : QVariant();
}

std::optional<qint64> number(const QSqlQuery &query, int column)
{
    return query.isNull(column) ? std::nullopt : std::optional(query.value(column).toLongLong());
}

} // namespace

std::optional<QList<WaterSheet>> WaterRepository::ofHouse(const QString &houseId)
{
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral(
        "SELECT id, year FROM water_sheet WHERE house_id = ? ORDER BY year DESC"));
    query.addBindValue(houseId);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    QList<WaterSheet> sheets;
    while (query.next())
        sheets.append({query.value(0).toString(), houseId, query.value(1).toInt(), {}});
    return sheets;
}

std::optional<WaterSheet> WaterRepository::find(const QString &id)
{
    QSqlQuery query(m_database.connection());
    const auto run = [this, &query, &id](const QString &statement) {
        query.prepare(statement);
        query.addBindValue(id);
        if (query.exec())
            return true;
        m_error = query.lastError().text();
        return false;
    };
    if (!run(QStringLiteral("SELECT house_id, year FROM water_sheet WHERE id = ?")))
        return std::nullopt;
    if (!query.next()) {
        m_error = QStringLiteral("Die Wasserstände sind nicht mehr vorhanden.");
        return std::nullopt;
    }
    WaterSheet sheet{id, query.value(0).toString(), query.value(1).toInt(), {}};

    if (!run(QStringLiteral("SELECT meter_id, apartment_id, name, number FROM water_meter"
                            " WHERE sheet_id = ? ORDER BY position")))
        return std::nullopt;
    QHash<QString, qsizetype> positions;
    while (query.next()) {
        positions.insert(query.value(0).toString(), sheet.meters.size());
        sheet.meters.append({query.value(0).toString(), query.value(1).toString(),
                             query.value(2).toString(), query.value(3).toString()});
    }

    if (!run(QStringLiteral("SELECT meter_id, tenancy_id, start_milli, end_milli"
                            " FROM water_reading WHERE sheet_id = ?")))
        return std::nullopt;
    while (query.next()) {
        sheet.meters[positions.value(query.value(0).toString())].readings.insert(
            query.value(1).toString(), {number(query, 2), number(query, 3)});
    }

    if (!run(QStringLiteral("SELECT meter_id, name, number, start_milli, end_milli"
                            " FROM main_meter WHERE sheet_id = ? ORDER BY position")))
        return std::nullopt;
    while (query.next()) {
        sheet.mainMeters.append({query.value(0).toString(), query.value(1).toString(),
                                 query.value(2).toString(), {number(query, 3), number(query, 4)}});
    }
    return sheet;
}

std::optional<QString> WaterRepository::idOf(const QString &houseId, int year)
{
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("SELECT id FROM water_sheet WHERE house_id = ? AND year = ?"));
    query.addBindValue(houseId);
    query.addBindValue(year);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    return query.next() ? query.value(0).toString() : QString();
}

std::optional<Water::Result> WaterRepository::evaluate(const WaterSheet &sheet)
{
    ApartmentRepository apartmentRepository(m_database);
    const auto apartments = apartmentRepository.ofHouse(sheet.houseId, QDate::currentDate());
    if (!apartments) {
        m_error = apartmentRepository.errorString();
        return std::nullopt;
    }
    TenancyRepository tenancyRepository(m_database);
    const auto tenancies = tenancyRepository.ofHouse(sheet.houseId);
    if (!tenancies) {
        m_error = tenancyRepository.errorString();
        return std::nullopt;
    }
    const auto previousId = idOf(sheet.houseId, sheet.year - 1);
    if (!previousId)
        return std::nullopt;
    std::optional<WaterSheet> previous;
    // Beim Ändern des Jahres kann die gespeicherte Fassung noch auf dem Vorjahr stehen.
    if (!previousId->isEmpty() && *previousId != sheet.id) {
        previous = find(*previousId);
        if (!previous)
            return std::nullopt;
    }
    return Water::evaluate(sheet, previous ? &*previous : nullptr, *apartments, *tenancies);
}

std::optional<QHash<QString, qint64>> WaterRepository::consumption(const QString &houseId, int year)
{
    const auto id = idOf(houseId, year);
    if (!id)
        return std::nullopt;
    QHash<QString, qint64> values;
    if (id->isEmpty())
        return values;
    const auto sheet = find(*id);
    const auto result = sheet ? evaluate(*sheet) : std::nullopt;
    if (!result)
        return std::nullopt;
    for (const Water::Share &share : result->shares) {
        if (share.sumMilli)
            values.insert(share.tenancy.id, *share.sumMilli);
    }
    return values;
}

bool WaterRepository::save(WaterSheet &sheet)
{
    if (!check(sheet))
        return false;
    const bool isNew = sheet.id.isEmpty();
    const QString id = isNew ? QUuid::createUuid().toString(QUuid::WithoutBraces) : sheet.id;

    // Alles oder nichts, damit nie eine halbe Liste gespeichert ist.
    QSqlDatabase db = m_database.connection();
    if (!db.transaction()) {
        m_error = db.lastError().text();
        return false;
    }
    if (!write(sheet, id, isNew)) {
        db.rollback();
        return false;
    }
    if (!db.commit()) {
        m_error = db.lastError().text();
        db.rollback();
        return false;
    }
    sheet.id = id;
    return true;
}

bool WaterRepository::check(const WaterSheet &sheet)
{
    if (sheet.year < 1900 || sheet.year > 9999) {
        m_error = QStringLiteral("Bitte das Jahr der Wasserstände eingeben. Beispiel: 2025");
        return false;
    }
    for (const WaterMeter &meter : sheet.meters) {
        if (meter.name.trimmed().isEmpty()) {
            m_error = QStringLiteral("Bitte jedem Zähler eine Bezeichnung geben. Beispiel: Bad");
            return false;
        }
    }
    for (const MainMeter &meter : sheet.mainMeters) {
        if (meter.name.trimmed().isEmpty()) {
            m_error = QStringLiteral("Bitte jeder Hauptwasseruhr eine Bezeichnung geben. "
                                     "Beispiel: Haus");
            return false;
        }
    }
    const auto existing = idOf(sheet.houseId, sheet.year);
    if (!existing)
        return false;
    if (!existing->isEmpty() && *existing != sheet.id) {
        m_error = QStringLiteral("Für %1 gibt es in diesem Haus schon Wasserstände.")
                      .arg(sheet.year);
        return false;
    }
    return true;
}

bool WaterRepository::write(const WaterSheet &sheet, const QString &id, bool isNew)
{
    QSqlQuery query(m_database.connection());
    const auto run = [this, &query](const QString &statement, const QVariantList &values) {
        query.prepare(statement);
        for (const QVariant &value : values)
            query.addBindValue(value);
        if (query.exec())
            return true;
        m_error = query.lastError().text();
        return false;
    };

    if (!run(isNew ? QStringLiteral("INSERT INTO water_sheet (year, house_id, id) VALUES (?, ?, ?)")
                   : QStringLiteral("UPDATE water_sheet SET year = ? WHERE house_id = ? AND id = ?"),
             {sheet.year, sheet.houseId, id}))
        return false;
    if (query.numRowsAffected() != 1) {
        m_error = QStringLiteral("Die Wasserstände sind nicht mehr vorhanden.");
        return false;
    }
    // Damit verschwinden auch die Stände.
    if (!run(QStringLiteral("DELETE FROM water_meter WHERE sheet_id = ?"), {id}))
        return false;

    for (qsizetype position = 0; position < sheet.meters.size(); ++position) {
        const WaterMeter &meter = sheet.meters.at(position);
        if (!run(QStringLiteral("INSERT INTO water_meter (sheet_id, meter_id, apartment_id,"
                                " position, name, number) VALUES (?, ?, ?, ?, ?, ?)"),
                 {id, meter.id, meter.apartmentId, position, Format::cleaned(meter.name),
                  Format::cleaned(meter.number)}))
            return false;
        for (auto it = meter.readings.begin(); it != meter.readings.end(); ++it) {
            if (!run(QStringLiteral("INSERT INTO water_reading (sheet_id, meter_id, tenancy_id,"
                                    " start_milli, end_milli) VALUES (?, ?, ?, ?, ?)"),
                     {id, meter.id, it.key(), toVariant(it->startMilli), toVariant(it->endMilli)}))
                return false;
        }
    }

    if (!run(QStringLiteral("DELETE FROM main_meter WHERE sheet_id = ?"), {id}))
        return false;
    for (qsizetype position = 0; position < sheet.mainMeters.size(); ++position) {
        const MainMeter &meter = sheet.mainMeters.at(position);
        if (!run(QStringLiteral("INSERT INTO main_meter (sheet_id, meter_id, position, name,"
                                " number, start_milli, end_milli) VALUES (?, ?, ?, ?, ?, ?, ?)"),
                 {id, meter.id, position, Format::cleaned(meter.name),
                  Format::cleaned(meter.number), toVariant(meter.reading.startMilli),
                  toVariant(meter.reading.endMilli)}))
            return false;
    }
    return true;
}

bool WaterRepository::remove(const QString &id)
{
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("DELETE FROM water_sheet WHERE id = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}
