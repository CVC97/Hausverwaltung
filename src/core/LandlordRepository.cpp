#include "LandlordRepository.h"

#include "Database.h"
#include "Format.h"

#include <QSqlError>
#include <QSqlQuery>

std::optional<Landlord> LandlordRepository::load()
{
    QSqlQuery query(m_database.connection());
    if (!query.exec(QStringLiteral("SELECT name, street, postal_code, city, phone, fax, email,"
                                   " bank, iban, bic FROM landlord"))) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    if (!query.next())
        return Landlord();
    const auto text = [&query](int column) { return query.value(column).toString(); };
    return Landlord{text(0), text(1), text(2), text(3), text(4),
                    text(5), text(6), text(7), text(8), text(9)};
}

bool LandlordRepository::save(const Landlord &landlord)
{
    if (landlord.name.trimmed().isEmpty()) {
        m_error = QStringLiteral("Bitte den Namen des Vermieters eingeben.");
        return false;
    }
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO landlord (id, name, street, postal_code,"
                                 " city, phone, fax, email, bank, iban, bic)"
                                 " VALUES (1, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    for (const QString &value : {landlord.name, landlord.street, landlord.postalCode, landlord.city,
                                 landlord.phone, landlord.fax, landlord.email, landlord.bank,
                                 landlord.iban, landlord.bic})
        query.addBindValue(Format::cleaned(value));
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}
