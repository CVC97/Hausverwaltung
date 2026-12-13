#include "TenancyRepository.h"

#include "Database.h"
#include "Format.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {

QVariant endValue(const Tenancy &tenancy)
{
    return tenancy.end ? QVariant(tenancy.end->toString(Qt::ISODate)) : QVariant();
}

} // namespace

std::optional<QList<Tenancy>> TenancyRepository::ofApartment(const QString &apartmentId)
{
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("SELECT id, tenant, start_date, end_date FROM tenancy"
                                 " WHERE apartment_id = ? ORDER BY start_date DESC"));
    query.addBindValue(apartmentId);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    QList<Tenancy> tenancies;
    while (query.next()) {
        Tenancy tenancy;
        tenancy.id = query.value(0).toString();
        tenancy.apartmentId = apartmentId;
        tenancy.tenant = query.value(1).toString();
        tenancy.start = QDate::fromString(query.value(2).toString(), Qt::ISODate);
        if (!query.isNull(3))
            tenancy.end = QDate::fromString(query.value(3).toString(), Qt::ISODate);
        tenancies.append(tenancy);
    }
    return tenancies;
}

bool TenancyRepository::save(Tenancy &tenancy)
{
    if (tenancy.tenant.trimmed().isEmpty()) {
        m_error = QStringLiteral("Bitte den Namen des Mieters eingeben.");
        return false;
    }
    if (!tenancy.start.isValid()) {
        m_error = QStringLiteral("Bitte das Einzugsdatum eingeben.");
        return false;
    }
    if (tenancy.end && *tenancy.end < tenancy.start) {
        m_error = QStringLiteral("Der Auszug liegt vor dem Einzug. Bitte die Daten prüfen.");
        return false;
    }
    if (!checkOverlap(tenancy))
        return false;

    const bool isNew = tenancy.id.isEmpty();
    const QString id = isNew ? QUuid::createUuid().toString(QUuid::WithoutBraces) : tenancy.id;

    QSqlQuery query(m_database.connection());
    query.prepare(isNew
        ? QStringLiteral("INSERT INTO tenancy (tenant, start_date, end_date, apartment_id, id)"
                         " VALUES (?, ?, ?, ?, ?)")
        : QStringLiteral("UPDATE tenancy SET tenant = ?, start_date = ?, end_date = ?"
                         " WHERE apartment_id = ? AND id = ?"));
    query.addBindValue(Format::cleaned(tenancy.tenant));
    query.addBindValue(tenancy.start.toString(Qt::ISODate));
    query.addBindValue(endValue(tenancy));
    query.addBindValue(tenancy.apartmentId);
    query.addBindValue(id);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    if (query.numRowsAffected() != 1) {
        m_error = QStringLiteral("Das Mietverhältnis ist nicht mehr vorhanden.");
        return false;
    }
    tenancy.id = id;
    return true;
}

bool TenancyRepository::checkOverlap(const Tenancy &tenancy)
{
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral(
        "SELECT tenant, start_date, end_date FROM tenancy"
        " WHERE apartment_id = ? AND id <> ?"
        " AND start_date <= coalesce(?, '9999-12-31')"
        " AND coalesce(end_date, '9999-12-31') >= ?"
        " ORDER BY start_date LIMIT 1"));
    query.addBindValue(tenancy.apartmentId);
    query.addBindValue(Format::cleaned(tenancy.id));
    query.addBindValue(endValue(tenancy));
    query.addBindValue(tenancy.start.toString(Qt::ISODate));
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    if (!query.next())
        return true;

    const QString other = query.value(0).toString();
    const QString start = Format::date(QDate::fromString(query.value(1).toString(), Qt::ISODate));
    if (query.isNull(2)) {
        m_error = QStringLiteral("In dieser Zeit ist die Wohnung schon an %1 vermietet (seit %2). "
                                 "Bei einem Mieterwechsel bitte dort zuerst den Auszug eintragen.")
                      .arg(other, start);
    } else {
        const QString end = Format::date(QDate::fromString(query.value(2).toString(), Qt::ISODate));
        m_error = QStringLiteral("In dieser Zeit ist die Wohnung schon an %1 vermietet "
                                 "(%2 bis %3). Bitte die Daten prüfen.")
                      .arg(other, start, end);
    }
    return false;
}

bool TenancyRepository::remove(const QString &id)
{
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("DELETE FROM tenancy WHERE id = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}
