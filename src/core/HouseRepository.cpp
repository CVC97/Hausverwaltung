#include "HouseRepository.h"

#include "Database.h"
#include "Format.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include <algorithm>

std::optional<QList<House>> HouseRepository::all()
{
    QSqlQuery query(m_database.connection());
    if (!query.exec(QStringLiteral(
            "SELECT h.id, h.name, h.street, h.postal_code, h.city,"
            " (SELECT count(*) FROM apartment a WHERE a.house_id = h.id),"
            " (SELECT count(*) FROM tenancy t JOIN apartment a ON a.id = t.apartment_id"
            "  WHERE a.house_id = h.id),"
            " (SELECT count(*) FROM statement s WHERE s.house_id = h.id),"
            " (SELECT count(*) FROM water_sheet w WHERE w.house_id = h.id)"
            " FROM house h ORDER BY h.id"))) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    QList<House> houses;
    while (query.next()) {
        houses.append({query.value(0).toString(), query.value(1).toString(),
                       query.value(2).toString(), query.value(3).toString(),
                       query.value(4).toString(), query.value(5).toInt(),
                       query.value(6).toInt(), query.value(7).toInt(),
                       query.value(8).toInt()});
    }
    std::stable_sort(houses.begin(), houses.end(), [](const House &a, const House &b) {
        return Format::naturalLess(a.name, b.name);
    });
    return houses;
}

bool HouseRepository::save(House &house)
{
    if (house.name.trimmed().isEmpty()) {
        m_error = QStringLiteral("Bitte einen Namen für das Haus eingeben.");
        return false;
    }
    const bool isNew = house.id.isEmpty();
    const QString id = isNew ? QUuid::createUuid().toString(QUuid::WithoutBraces) : house.id;

    QSqlQuery query(m_database.connection());
    query.prepare(isNew
        ? QStringLiteral("INSERT INTO house (name, street, postal_code, city, id)"
                         " VALUES (?, ?, ?, ?, ?)")
        : QStringLiteral("UPDATE house SET name = ?, street = ?, postal_code = ?, city = ?"
                         " WHERE id = ?"));
    query.addBindValue(Format::cleaned(house.name));
    query.addBindValue(Format::cleaned(house.street));
    query.addBindValue(Format::cleaned(house.postalCode));
    query.addBindValue(Format::cleaned(house.city));
    query.addBindValue(id);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    if (query.numRowsAffected() != 1) {
        m_error = QStringLiteral("Das Haus ist nicht mehr vorhanden.");
        return false;
    }
    house.id = id;
    return true;
}

bool HouseRepository::remove(const QString &id)
{
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("DELETE FROM house WHERE id = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}
