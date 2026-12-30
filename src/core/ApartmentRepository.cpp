#include "ApartmentRepository.h"

#include "Database.h"
#include "Format.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

QString Apartment::label(int number, const QString &name)
{
    return number > 0 ? QStringLiteral("%1 · %2").arg(QString::number(number), name) : name;
}

std::optional<QList<Apartment>> ApartmentRepository::ofHouse(const QString &houseId,
                                                             const QDate &today)
{
    return select(QStringLiteral("a.house_id"), houseId, today);
}

std::optional<Apartment> ApartmentRepository::find(const QString &id, const QDate &today)
{
    const auto apartments = select(QStringLiteral("a.id"), id, today);
    if (!apartments || apartments->isEmpty())
        return std::nullopt;
    return apartments->constFirst();
}

std::optional<QList<Apartment>> ApartmentRepository::select(const QString &column,
                                                            const QString &value,
                                                            const QDate &today)
{
    // Mietverhältnisse überschneiden sich nie, daher höchstens eine Zeile pro Wohnung.
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral(
        "SELECT a.id, a.name, a.area_centi,"
        " (SELECT count(*) FROM tenancy n WHERE n.apartment_id = a.id),"
        " t.tenant, t.start_date, a.house_id, a.number, a.vacant_since"
        " FROM apartment a LEFT JOIN tenancy t ON t.apartment_id = a.id"
        "  AND t.start_date <= ? AND (t.end_date IS NULL OR t.end_date >= ?)"
        " WHERE %1 = ? ORDER BY %2")
                      .arg(column, Numbering::orderBy(QStringLiteral("a"))));
    query.addBindValue(today.toString(Qt::ISODate));
    query.addBindValue(today.toString(Qt::ISODate));
    query.addBindValue(value);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    QList<Apartment> apartments;
    while (query.next()) {
        Apartment apartment;
        apartment.id = query.value(0).toString();
        apartment.houseId = query.value(6).toString();
        apartment.name = query.value(1).toString();
        if (!query.isNull(2))
            apartment.areaCenti = query.value(2).toInt();
        apartment.number = query.value(7).toInt();
        apartment.tenancyCount = query.value(3).toInt();
        apartment.currentTenant = query.value(4).toString();
        apartment.currentSince = QDate::fromString(query.value(5).toString(), Qt::ISODate);
        apartment.vacantSince = QDate::fromString(query.value(8).toString(), Qt::ISODate);
        apartments.append(apartment);
    }
    return apartments;
}

std::optional<int> ApartmentRepository::vacantCount(const QDate &today)
{
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral(
        "SELECT count(*) FROM apartment a WHERE NOT EXISTS ("
        " SELECT 1 FROM tenancy t WHERE t.apartment_id = a.id"
        " AND t.start_date <= ? AND (t.end_date IS NULL OR t.end_date >= ?))"));
    query.addBindValue(today.toString(Qt::ISODate));
    query.addBindValue(today.toString(Qt::ISODate));
    if (!query.exec() || !query.next()) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    return query.value(0).toInt();
}

bool ApartmentRepository::save(Apartment &apartment)
{
    if (apartment.name.trimmed().isEmpty()) {
        m_error = QStringLiteral("Bitte eine Bezeichnung für die Wohnung eingeben.");
        return false;
    }
    const bool isNew = apartment.id.isEmpty();
    const QString id = isNew ? QUuid::createUuid().toString(QUuid::WithoutBraces) : apartment.id;

    Numbering numbers = numbering(apartment.houseId);
    const auto number = numbers.claim(
        apartment.number, apartment.id,
        QStringLiteral("Bitte eine Nummer für die Wohnung eingeben. Beispiel: 1"),
        QStringLiteral("Die Nummer %1 hat in diesem Haus schon die Wohnung „%2“."));
    if (!number) {
        m_error = numbers.errorString();
        return false;
    }

    QSqlQuery query(m_database.connection());
    query.prepare(isNew
        ? QStringLiteral("INSERT INTO apartment (name, area_centi, number, house_id, id)"
                         " VALUES (?, ?, ?, ?, ?)")
        : QStringLiteral("UPDATE apartment SET name = ?, area_centi = ?, number = ?"
                         " WHERE house_id = ? AND id = ?"));
    query.addBindValue(Format::cleaned(apartment.name));
    query.addBindValue(apartment.areaCenti ? QVariant(*apartment.areaCenti) : QVariant());
    query.addBindValue(*number);
    query.addBindValue(apartment.houseId);
    query.addBindValue(id);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    if (query.numRowsAffected() != 1) {
        m_error = QStringLiteral("Die Wohnung ist nicht mehr vorhanden.");
        return false;
    }
    apartment.id = id;
    apartment.number = *number;
    return true;
}

Numbering ApartmentRepository::numbering(const QString &houseId)
{
    return Numbering(m_database, QStringLiteral("apartment"), QStringLiteral("house_id"), houseId);
}

bool ApartmentRepository::remove(const QString &id)
{
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("DELETE FROM apartment WHERE id = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}
