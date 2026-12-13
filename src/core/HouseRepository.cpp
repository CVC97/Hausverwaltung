#include "HouseRepository.h"

#include "Database.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

std::optional<QList<House>> HouseRepository::all()
{
    QSqlQuery query(m_database.connection());
    if (!query.exec(QStringLiteral("SELECT id, name, street, postal_code, city FROM house "
                                   "ORDER BY name COLLATE NOCASE, id"))) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    QList<House> houses;
    while (query.next()) {
        houses.append({query.value(0).toString(), query.value(1).toString(),
                       query.value(2).toString(), query.value(3).toString(),
                       query.value(4).toString()});
    }
    return houses;
}

bool HouseRepository::add(House &house)
{
    if (house.name.trimmed().isEmpty()) {
        m_error = QStringLiteral("Bitte einen Namen für das Haus eingeben.");
        return false;
    }
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);

    // SQLite-Spalten sind NOT NULL, ein QString() ohne Inhalt würde als NULL gespeichert.
    const auto text = [](const QString &value) {
        const QString trimmed = value.trimmed();
        return trimmed.isNull() ? QStringLiteral("") : trimmed;
    };

    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("INSERT INTO house (id, name, street, postal_code, city) "
                                 "VALUES (?, ?, ?, ?, ?)"));
    query.addBindValue(id);
    query.addBindValue(text(house.name));
    query.addBindValue(text(house.street));
    query.addBindValue(text(house.postalCode));
    query.addBindValue(text(house.city));
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    house.id = id;
    return true;
}
