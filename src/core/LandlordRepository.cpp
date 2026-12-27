#include "LandlordRepository.h"

#include "Database.h"
#include "Format.h"

#include <QSqlError>
#include <QSqlQuery>

std::optional<Landlord> LandlordRepository::load()
{
    QSqlQuery query(m_database.connection());
    if (!query.exec(QStringLiteral("SELECT name, street, postal_code, city, phone, fax, email,"
                                   " bank, iban, bic, classic, qr_code, explanation,"
                                   " payment_days FROM landlord"))) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    if (!query.next())
        return Landlord();
    const auto text = [&query](int column) { return query.value(column).toString(); };
    return Landlord{text(0), text(1), text(2), text(3), text(4),
                    text(5), text(6), text(7), text(8), text(9),
                    {query.value(10).toBool(), query.value(11).toBool(),
                     query.value(12).toBool(), query.value(13).toInt()}};
}

bool LandlordRepository::save(const Landlord &landlord)
{
    if (landlord.name.trimmed().isEmpty()) {
        m_error = QStringLiteral("Bitte den Namen des Vermieters eingeben.");
        return false;
    }
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO landlord (id, name, street, postal_code,"
                                 " city, phone, fax, email, bank, iban, bic,"
                                 " classic, qr_code, explanation, payment_days)"
                                 " VALUES (1, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    for (const QString &value : {landlord.name, landlord.street, landlord.postalCode, landlord.city,
                                 landlord.phone, landlord.fax, landlord.email, landlord.bank,
                                 landlord.iban, landlord.bic})
        query.addBindValue(Format::cleaned(value));
    query.addBindValue(landlord.letter.classic);
    query.addBindValue(landlord.letter.qrCode);
    query.addBindValue(landlord.letter.explanation);
    query.addBindValue(landlord.letter.paymentDays);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}
