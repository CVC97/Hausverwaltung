#include "DeviationRepository.h"

#include "Database.h"
#include "Format.h"
#include "TenancyRepository.h"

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
    // Von Hand Eingetragenes, dazu die Beträge, für die eine Abweichung bestätigt wurde.
    QSqlQuery query(m_database.connection());
    if (!query.exec(QStringLiteral(
            "SELECT s.id, h.id, a.id, t.id, h.name, a.name, t.tenant, s.year,"
            " v.operating_prepaid_cents, v.heating_prepaid_cents,"
            " c.tenancy_id IS NOT NULL, c.operating_cents, c.heating_cents,"
            " c.agreed_operating_cents, c.agreed_heating_cents"
            " FROM tenant_values v"
            " JOIN statement s ON s.id = v.statement_id"
            " JOIN tenancy t ON t.id = v.tenancy_id"
            " JOIN apartment a ON a.id = t.apartment_id"
            " JOIN house h ON h.id = a.house_id"
            " LEFT JOIN cleared_deviation c"
            "  ON c.statement_id = v.statement_id AND c.tenancy_id = v.tenancy_id"
            " WHERE v.operating_prepaid_cents IS NOT NULL OR v.heating_prepaid_cents IS NOT NULL"))) {
        m_error = query.lastError().text();
        return std::nullopt;
    }

    TenancyRepository tenancies(m_database);
    QHash<QString, QHash<QString, Tenancy>> houses; // je Haus nur einmal laden
    QList<Deviation> result;
    while (query.next()) {
        Deviation deviation{query.value(0).toString(), query.value(1).toString(),
                            query.value(2).toString(), query.value(3).toString(),
                            query.value(4).toString(), query.value(5).toString(),
                            query.value(6).toString(), query.value(7).toInt(),
                            number(query, 8), number(query, 9), {}, false};
        if (!houses.contains(deviation.houseId)) {
            const auto list = tenancies.ofHouse(deviation.houseId);
            if (!list) {
                m_error = tenancies.errorString();
                return std::nullopt;
            }
            QHash<QString, Tenancy> byId;
            for (const Tenancy &tenancy : *list)
                byId.insert(tenancy.id, tenancy);
            houses.insert(deviation.houseId, byId);
        }
        const auto agreed = Billing::agreedPrepaid(
            houses.value(deviation.houseId).value(deviation.tenancyId), deviation.year);
        if (!agreed)
            continue;
        deviation.agreed = *agreed;
        if (deviation.operatingCents.value_or(agreed->operatingCents) == agreed->operatingCents
            && deviation.heatingCents.value_or(agreed->heatingCents) == agreed->heatingCents)
            continue;
        deviation.cleared = query.value(10).toBool()
            && number(query, 11) == deviation.operatingCents
            && number(query, 12) == deviation.heatingCents
            && number(query, 13) == agreed->operatingCents
            && number(query, 14) == agreed->heatingCents;
        result.append(deviation);
    }
    std::stable_sort(result.begin(), result.end(), [](const Deviation &a, const Deviation &b) {
        if (a.year != b.year)
            return a.year > b.year;
        if (a.houseName != b.houseName)
            return Format::naturalLess(a.houseName, b.houseName);
        if (a.apartmentName != b.apartmentName)
            return Format::naturalLess(a.apartmentName, b.apartmentName);
        return Format::naturalLess(a.tenant, b.tenant);
    });
    return result;
}

bool DeviationRepository::setCleared(const Deviation &deviation, bool cleared)
{
    QSqlQuery query(m_database.connection());
    query.prepare(cleared
        ? QStringLiteral("INSERT OR REPLACE INTO cleared_deviation (statement_id, tenancy_id,"
                         " operating_cents, heating_cents, agreed_operating_cents,"
                         " agreed_heating_cents) VALUES (?, ?, ?, ?, ?, ?)")
        : QStringLiteral("DELETE FROM cleared_deviation WHERE statement_id = ? AND tenancy_id = ?"));
    query.addBindValue(deviation.statementId);
    query.addBindValue(deviation.tenancyId);
    if (cleared) {
        query.addBindValue(toVariant(deviation.operatingCents));
        query.addBindValue(toVariant(deviation.heatingCents));
        query.addBindValue(deviation.agreed.operatingCents);
        query.addBindValue(deviation.agreed.heatingCents);
    }
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}
