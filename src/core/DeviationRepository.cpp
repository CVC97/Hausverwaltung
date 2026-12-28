#include "DeviationRepository.h"

#include "Database.h"
#include "Format.h"
#include "Numbering.h"
#include "TenancyRepository.h"
#include "WaterRepository.h"

#include <QHash>
#include <QSqlError>
#include <QSqlQuery>

#include <algorithm>

namespace {

std::optional<qint64> number(const QSqlQuery &query, int column)
{
    return query.isNull(column) ? std::nullopt : std::optional(query.value(column).toLongLong());
}

QVariant toVariant(const std::optional<qint64> &value)
{
    return value ? QVariant(*value) : QVariant();
}

} // namespace

std::optional<QList<Deviation>> DeviationRepository::all()
{
    QList<Deviation> result;
    if (!addStatements(result) || !addReadings(result))
        return std::nullopt;
    // Je Jahr in der Reihenfolge der Häuser und ihrer Wohnungen.
    QSqlQuery query(m_database.connection());
    if (!query.exec(QStringLiteral("SELECT a.id FROM apartment a JOIN house h ON h.id = a.house_id"
                                   " ORDER BY %1, %2")
                        .arg(Numbering::orderBy(QStringLiteral("h")),
                             Numbering::orderBy(QStringLiteral("a"))))) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    QHash<QString, int> places;
    while (query.next())
        places.insert(query.value(0).toString(), static_cast<int>(places.size()));
    std::stable_sort(result.begin(), result.end(), [&places](const Deviation &a, const Deviation &b) {
        if (a.year != b.year)
            return a.year > b.year;
        if (a.apartmentId != b.apartmentId)
            return places.value(a.apartmentId) < places.value(b.apartmentId);
        return Format::naturalLess(a.tenant, b.tenant);
    });
    return result;
}

bool DeviationRepository::addStatements(QList<Deviation> &result)
{
    // Von Hand Eingetragenes, dazu die Werte, für die eine Abweichung bestätigt wurde. Der
    // Verbrauch zählt nur, wenn die Abrechnung ihn auch verwendet.
    QSqlQuery query(m_database.connection());
    if (!query.exec(QStringLiteral(
            "SELECT s.id, h.id, a.id, t.id, h.name, a.name, t.tenant, s.year,"
            " v.operating_prepaid_cents, v.heating_prepaid_cents,"
            " CASE WHEN EXISTS (SELECT 1 FROM cost k WHERE k.statement_id = s.id"
            "  AND k.cost_key = 'water') THEN v.water_milli END,"
            " c.tenancy_id IS NOT NULL, c.operating_cents, c.heating_cents, c.water_milli,"
            " c.agreed_operating_cents, c.agreed_heating_cents, c.metered_milli"
            " FROM tenant_values v"
            " JOIN statement s ON s.id = v.statement_id"
            " JOIN tenancy t ON t.id = v.tenancy_id"
            " JOIN apartment a ON a.id = t.apartment_id"
            " JOIN house h ON h.id = a.house_id"
            " LEFT JOIN cleared_deviation c"
            "  ON c.statement_id = v.statement_id AND c.tenancy_id = v.tenancy_id"
            " WHERE v.operating_prepaid_cents IS NOT NULL OR v.heating_prepaid_cents IS NOT NULL"
            "  OR v.water_milli IS NOT NULL"))) {
        m_error = query.lastError().text();
        return false;
    }

    TenancyRepository tenancies(m_database);
    WaterRepository water(m_database);
    // Je Haus und je Abrechnung nur einmal laden.
    QHash<QString, QHash<QString, Tenancy>> houses;
    QHash<QString, QHash<QString, qint64>> consumptions;
    while (query.next()) {
        Deviation deviation;
        deviation.statementId = query.value(0).toString();
        deviation.houseId = query.value(1).toString();
        deviation.apartmentId = query.value(2).toString();
        deviation.tenancyId = query.value(3).toString();
        deviation.houseName = query.value(4).toString();
        deviation.apartmentName = query.value(5).toString();
        deviation.tenant = query.value(6).toString();
        deviation.year = query.value(7).toInt();
        deviation.operatingCents = number(query, 8);
        deviation.heatingCents = number(query, 9);
        deviation.waterMilli = number(query, 10);

        if (deviation.operatingCents || deviation.heatingCents) {
            if (!houses.contains(deviation.houseId)) {
                const auto list = tenancies.ofHouse(deviation.houseId);
                if (!list) {
                    m_error = tenancies.errorString();
                    return false;
                }
                QHash<QString, Tenancy> byId;
                for (const Tenancy &tenancy : *list)
                    byId.insert(tenancy.id, tenancy);
                houses.insert(deviation.houseId, byId);
            }
            deviation.agreed = Billing::agreedPrepaid(
                houses.value(deviation.houseId).value(deviation.tenancyId), deviation.year);
        }
        if (deviation.waterMilli) {
            if (!consumptions.contains(deviation.statementId)) {
                const auto values = water.consumption(deviation.houseId, deviation.year);
                if (!values) {
                    m_error = water.errorString();
                    return false;
                }
                consumptions.insert(deviation.statementId, *values);
            }
            const QHash<QString, qint64> values = consumptions.value(deviation.statementId);
            if (values.contains(deviation.tenancyId))
                deviation.meteredMilli = values.value(deviation.tenancyId);
        }

        const auto differs = [](const std::optional<qint64> &entered, qint64 expected) {
            return entered && *entered != expected;
        };
        if (!(deviation.agreed && differs(deviation.operatingCents, deviation.agreed->operatingCents))
            && !(deviation.agreed && differs(deviation.heatingCents, deviation.agreed->heatingCents))
            && !(deviation.meteredMilli && differs(deviation.waterMilli, *deviation.meteredMilli)))
            continue;
        const auto agreed = deviation.agreed;
        deviation.cleared = query.value(11).toBool()
            && number(query, 12) == deviation.operatingCents
            && number(query, 13) == deviation.heatingCents
            && number(query, 14) == deviation.waterMilli
            && number(query, 15) == (agreed ? std::optional(agreed->operatingCents) : std::nullopt)
            && number(query, 16) == (agreed ? std::optional(agreed->heatingCents) : std::nullopt)
            && number(query, 17) == deviation.meteredMilli;
        result.append(deviation);
    }
    return true;
}

bool DeviationRepository::addReadings(QList<Deviation> &result)
{
    QSqlQuery query(m_database.connection());
    if (!query.exec(QStringLiteral(
            "SELECT DISTINCT s.id, h.name FROM water_reading r"
            " JOIN water_sheet s ON s.id = r.sheet_id JOIN house h ON h.id = s.house_id"
            " WHERE r.start_milli IS NOT NULL"))) {
        m_error = query.lastError().text();
        return false;
    }
    QList<std::pair<QString, QString>> sheets;
    while (query.next())
        sheets.append({query.value(0).toString(), query.value(1).toString()});

    // Bestätigte: Liste, Zähler und Mieter mit den beiden Ständen, für die das gilt.
    if (!query.exec(QStringLiteral("SELECT sheet_id, meter_id, tenancy_id, start_milli,"
                                   " previous_milli FROM cleared_reading"))) {
        m_error = query.lastError().text();
        return false;
    }
    QHash<QStringList, std::pair<qint64, qint64>> cleared;
    while (query.next())
        cleared.insert({query.value(0).toString(), query.value(1).toString(),
                        query.value(2).toString()},
                       {query.value(3).toLongLong(), query.value(4).toLongLong()});

    WaterRepository repository(m_database);
    for (const auto &[id, houseName] : std::as_const(sheets)) {
        const auto sheet = repository.find(id);
        const auto evaluated = sheet ? repository.evaluate(*sheet) : std::nullopt;
        if (!evaluated) {
            m_error = repository.errorString();
            return false;
        }
        for (const Water::Share &share : evaluated->shares) {
            for (const Water::Line &line : share.lines) {
                if (!line.startMilli || !line.previousMilli
                    || *line.startMilli == *line.previousMilli)
                    continue;
                Deviation deviation;
                deviation.sheetId = id;
                deviation.houseId = sheet->houseId;
                deviation.apartmentId = share.tenancy.apartmentId;
                deviation.tenancyId = share.tenancy.id;
                deviation.houseName = houseName;
                deviation.apartmentName = share.apartmentName;
                deviation.tenant = share.tenancy.tenant;
                deviation.year = sheet->year;
                deviation.meterId = line.meterId;
                deviation.meterName = line.name;
                deviation.startMilli = *line.startMilli;
                deviation.previousMilli = *line.previousMilli;
                const auto it = cleared.constFind({id, line.meterId, share.tenancy.id});
                deviation.cleared = it != cleared.constEnd()
                    && *it == std::pair(deviation.startMilli, deviation.previousMilli);
                result.append(deviation);
            }
        }
    }
    return true;
}

bool DeviationRepository::setCleared(const Deviation &deviation, bool cleared)
{
    const bool reading = !deviation.sheetId.isEmpty();
    QString statement;
    QVariantList values;
    if (reading) {
        statement = cleared
            ? QStringLiteral("INSERT OR REPLACE INTO cleared_reading (sheet_id, meter_id,"
                             " tenancy_id, start_milli, previous_milli) VALUES (?, ?, ?, ?, ?)")
            : QStringLiteral("DELETE FROM cleared_reading"
                             " WHERE sheet_id = ? AND meter_id = ? AND tenancy_id = ?");
        values = {deviation.sheetId, deviation.meterId, deviation.tenancyId};
        if (cleared)
            values << deviation.startMilli << deviation.previousMilli;
    } else {
        statement = cleared
            ? QStringLiteral("INSERT OR REPLACE INTO cleared_deviation (statement_id, tenancy_id,"
                             " operating_cents, heating_cents, water_milli, agreed_operating_cents,"
                             " agreed_heating_cents, metered_milli) VALUES (?, ?, ?, ?, ?, ?, ?, ?)")
            : QStringLiteral("DELETE FROM cleared_deviation"
                             " WHERE statement_id = ? AND tenancy_id = ?");
        values = {deviation.statementId, deviation.tenancyId};
        if (cleared) {
            const auto agreed = deviation.agreed;
            values << toVariant(deviation.operatingCents) << toVariant(deviation.heatingCents)
                   << toVariant(deviation.waterMilli)
                   << (agreed ? QVariant(agreed->operatingCents) : QVariant())
                   << (agreed ? QVariant(agreed->heatingCents) : QVariant())
                   << toVariant(deviation.meteredMilli);
        }
    }
    QSqlQuery query(m_database.connection());
    query.prepare(statement);
    for (const QVariant &value : std::as_const(values))
        query.addBindValue(value);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}
