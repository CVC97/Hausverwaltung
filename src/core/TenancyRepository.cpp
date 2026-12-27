#include "TenancyRepository.h"

#include "Database.h"
#include "Format.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include <algorithm>

namespace {

QVariant endValue(const Tenancy &tenancy)
{
    return tenancy.end ? QVariant(tenancy.end->toString(Qt::ISODate)) : QVariant();
}

} // namespace

std::optional<QList<Tenancy>> TenancyRepository::ofApartment(const QString &apartmentId)
{
    return select(QStringLiteral("apartment_id = ?"), apartmentId);
}

std::optional<QList<Tenancy>> TenancyRepository::ofHouse(const QString &houseId)
{
    return select(QStringLiteral("apartment_id IN (SELECT id FROM apartment WHERE house_id = ?)"),
                  houseId);
}

std::optional<QList<Tenancy>> TenancyRepository::select(const QString &condition,
                                                        const QString &value)
{
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("SELECT id, tenant, start_date, end_date, apartment_id, persons,"
                                 " salutation, street, town"
                                 " FROM tenancy WHERE %1 ORDER BY start_date DESC").arg(condition));
    query.addBindValue(value);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    QList<Tenancy> tenancies;
    while (query.next()) {
        Tenancy tenancy;
        tenancy.id = query.value(0).toString();
        tenancy.apartmentId = query.value(4).toString();
        tenancy.tenant = query.value(1).toString();
        tenancy.start = QDate::fromString(query.value(2).toString(), Qt::ISODate);
        if (!query.isNull(3))
            tenancy.end = QDate::fromString(query.value(3).toString(), Qt::ISODate);
        if (!query.isNull(5))
            tenancy.persons = query.value(5).toInt();
        tenancy.salutation = query.value(6).toString();
        tenancy.street = query.value(7).toString();
        tenancy.town = query.value(8).toString();
        tenancies.append(tenancy);
    }

    query.prepare(QStringLiteral("SELECT from_date, persons FROM person_change"
                                 " WHERE tenancy_id = ? ORDER BY from_date"));
    for (Tenancy &tenancy : tenancies) {
        query.bindValue(0, tenancy.id);
        if (!query.exec()) {
            m_error = query.lastError().text();
            return std::nullopt;
        }
        while (query.next())
            tenancy.changes.append({QDate::fromString(query.value(0).toString(), Qt::ISODate),
                                    query.value(1).toInt()});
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
    std::sort(tenancy.changes.begin(), tenancy.changes.end(),
              [](const PersonChange &a, const PersonChange &b) { return a.from < b.from; });
    if (tenancy.street.trimmed().isEmpty() != tenancy.town.trimmed().isEmpty()) {
        m_error = QStringLiteral("Zur Postanschrift gehören Straße und Ort. Bitte beides eingeben "
                                 "oder beides leer lassen.");
        return false;
    }
    if (!checkPersons(tenancy) || !checkOverlap(tenancy))
        return false;

    const bool isNew = tenancy.id.isEmpty();
    const QString id = isNew ? QUuid::createUuid().toString(QUuid::WithoutBraces) : tenancy.id;

    QSqlDatabase db = m_database.connection();
    if (!db.transaction()) {
        m_error = db.lastError().text();
        return false;
    }
    if (!write(tenancy, id, isNew)) {
        db.rollback();
        return false;
    }
    if (!db.commit()) {
        m_error = db.lastError().text();
        db.rollback();
        return false;
    }
    tenancy.id = id;
    return true;
}

bool TenancyRepository::write(const Tenancy &tenancy, const QString &id, bool isNew)
{
    QSqlQuery query(m_database.connection());
    query.prepare(isNew
        ? QStringLiteral("INSERT INTO tenancy (tenant, start_date, end_date, persons, salutation,"
                         " street, town, apartment_id, id) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)")
        : QStringLiteral("UPDATE tenancy SET tenant = ?, start_date = ?, end_date = ?, persons = ?,"
                         " salutation = ?, street = ?, town = ?"
                         " WHERE apartment_id = ? AND id = ?"));
    query.addBindValue(Format::cleaned(tenancy.tenant));
    query.addBindValue(tenancy.start.toString(Qt::ISODate));
    query.addBindValue(endValue(tenancy));
    query.addBindValue(tenancy.persons ? QVariant(*tenancy.persons) : QVariant());
    query.addBindValue(Format::cleaned(tenancy.salutation));
    query.addBindValue(Format::cleaned(tenancy.street));
    query.addBindValue(Format::cleaned(tenancy.town));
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

    query.prepare(QStringLiteral("DELETE FROM person_change WHERE tenancy_id = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    for (const PersonChange &change : tenancy.changes) {
        query.prepare(QStringLiteral(
            "INSERT INTO person_change (tenancy_id, from_date, persons) VALUES (?, ?, ?)"));
        query.addBindValue(id);
        query.addBindValue(change.from.toString(Qt::ISODate));
        query.addBindValue(change.persons);
        if (!query.exec()) {
            m_error = query.lastError().text();
            return false;
        }
    }
    return true;
}

bool TenancyRepository::checkPersons(const Tenancy &tenancy)
{
    if (!tenancy.persons && !tenancy.changes.isEmpty()) {
        m_error = QStringLiteral("Bitte auch die Personenzahl beim Einzug eingeben.");
        return false;
    }
    QDate previous = tenancy.start;
    for (const PersonChange &change : tenancy.changes) {
        const QString date = Format::date(change.from);
        if (change.from == previous && previous != tenancy.start) {
            m_error = QStringLiteral("Für den %1 sind zwei Personenzahlen eingetragen.").arg(date);
            return false;
        }
        if (change.from <= tenancy.start) {
            m_error = QStringLiteral("Die Änderung der Personenzahl am %1 liegt nicht nach dem "
                                     "Einzug. Bitte die Daten prüfen.").arg(date);
            return false;
        }
        if (tenancy.end && change.from > *tenancy.end) {
            m_error = QStringLiteral("Die Änderung der Personenzahl am %1 liegt nach dem Auszug. "
                                     "Bitte die Daten prüfen.").arg(date);
            return false;
        }
        previous = change.from;
    }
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
