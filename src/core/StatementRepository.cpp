#include "StatementRepository.h"

#include "Database.h"
#include "Format.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include <array>
#include <utility>

namespace {

// Diese Namen stehen in der Datenbank und dürfen sich nie ändern.
constexpr std::array<std::pair<CostKey, const char *>, 5> keyNames{{
    {CostKey::Unit, "unit"},
    {CostKey::Area, "area"},
    {CostKey::Persons, "persons"},
    {CostKey::Water, "water"},
    {CostKey::Heating, "heating"},
}};

QString keyName(CostKey key)
{
    for (const auto &[value, name] : keyNames) {
        if (value == key)
            return QString::fromLatin1(name);
    }
    Q_UNREACHABLE_RETURN({});
}

std::optional<CostKey> keyFromName(const QString &text)
{
    for (const auto &[value, name] : keyNames) {
        if (text == QLatin1StringView(name))
            return value;
    }
    return std::nullopt;
}

template<typename T>
QVariant toVariant(const std::optional<T> &value)
{
    return value ? QVariant::fromValue(*value) : QVariant();
}

std::optional<qint64> number(const QSqlQuery &query, int column)
{
    return query.isNull(column) ? std::nullopt : std::optional(query.value(column).toLongLong());
}

} // namespace

std::optional<QList<Statement>> StatementRepository::ofHouse(const QString &houseId)
{
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral(
        "SELECT id, year FROM statement WHERE house_id = ? ORDER BY year DESC"));
    query.addBindValue(houseId);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    QList<Statement> statements;
    while (query.next()) {
        Statement statement;
        statement.id = query.value(0).toString();
        statement.houseId = houseId;
        statement.year = query.value(1).toInt();
        statements.append(statement);
    }
    return statements;
}

std::optional<Statement> StatementRepository::find(const QString &id)
{
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("SELECT house_id, year FROM statement WHERE id = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    if (!query.next()) {
        m_error = QStringLiteral("Die Abrechnung ist nicht mehr vorhanden.");
        return std::nullopt;
    }
    Statement statement;
    statement.id = id;
    statement.houseId = query.value(0).toString();
    statement.year = query.value(1).toInt();

    query.prepare(QStringLiteral("SELECT name, cost_key, amount_cents, is_water FROM cost"
                                 " WHERE statement_id = ? ORDER BY position"));
    query.addBindValue(id);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    while (query.next()) {
        const auto key = keyFromName(query.value(1).toString());
        if (!key) {
            m_error = QStringLiteral("Unbekannter Verteilungsschlüssel in den Daten.");
            return std::nullopt;
        }
        statement.costs.append({query.value(0).toString(), *key, number(query, 2),
                                query.value(3).toBool()});
    }

    query.prepare(QStringLiteral("SELECT tenancy_id, heating_cents, water_milli,"
                                 " operating_prepaid_cents, heating_prepaid_cents FROM tenant_values WHERE statement_id = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    while (query.next()) {
        TenantValues values;
        values.heatingCents = number(query, 1);
        values.waterMilli = number(query, 2);
        values.operatingPrepaidCents = number(query, 3);
        values.heatingPrepaidCents = number(query, 4);
        statement.tenants.insert(query.value(0).toString(), values);
    }

    query.prepare(QStringLiteral("SELECT apartment_id, after_tenancy_id, heating_cents"
                                 " FROM vacancy_value WHERE statement_id = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    while (query.next())
        statement.vacancies.insert({query.value(0).toString(), query.value(1).toString()},
                                   query.value(2).toLongLong());
    return statement;
}

bool StatementRepository::save(Statement &statement, const QHash<QString, QDate> &vacantSince)
{
    if (!check(statement))
        return false;
    const bool isNew = statement.id.isEmpty();
    const QString id = isNew ? QUuid::createUuid().toString(QUuid::WithoutBraces) : statement.id;

    // Alles oder nichts, damit nie eine halbe Abrechnung gespeichert ist.
    QSqlDatabase db = m_database.connection();
    if (!db.transaction()) {
        m_error = db.lastError().text();
        return false;
    }
    if (!write(statement, id, isNew) || !writeVacantSince(vacantSince)) {
        db.rollback();
        return false;
    }
    if (!db.commit()) {
        m_error = db.lastError().text();
        db.rollback();
        return false;
    }
    statement.id = id;
    return true;
}

bool StatementRepository::check(const Statement &statement)
{
    if (statement.year < 1900 || statement.year > 9999) {
        m_error = QStringLiteral("Bitte das Jahr der Abrechnung eingeben. Beispiel: 2025");
        return false;
    }
    for (const Cost &cost : statement.costs) {
        if (cost.name.trimmed().isEmpty()) {
            m_error = QStringLiteral("Bitte jedem Posten einen Namen geben.");
            return false;
        }
    }
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral(
        "SELECT 1 FROM statement WHERE house_id = ? AND year = ? AND id <> ?"));
    query.addBindValue(statement.houseId);
    query.addBindValue(statement.year);
    query.addBindValue(Format::cleaned(statement.id));
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    if (query.next()) {
        m_error = QStringLiteral("Für %1 gibt es in diesem Haus schon eine Abrechnung.")
                      .arg(statement.year);
        return false;
    }
    return true;
}

bool StatementRepository::write(const Statement &statement, const QString &id, bool isNew)
{
    QSqlQuery query(m_database.connection());
    const auto run = [this, &query] {
        if (query.exec())
            return true;
        m_error = query.lastError().text();
        return false;
    };

    query.prepare(isNew
        ? QStringLiteral("INSERT INTO statement (year, house_id, id) VALUES (?, ?, ?)")
        : QStringLiteral("UPDATE statement SET year = ? WHERE house_id = ? AND id = ?"));
    query.addBindValue(statement.year);
    query.addBindValue(statement.houseId);
    query.addBindValue(id);
    if (!run())
        return false;
    if (query.numRowsAffected() != 1) {
        m_error = QStringLiteral("Die Abrechnung ist nicht mehr vorhanden.");
        return false;
    }

    for (const QString &table : {QStringLiteral("cost"), QStringLiteral("tenant_values"),
                                 QStringLiteral("vacancy_value")}) {
        query.prepare(QStringLiteral("DELETE FROM %1 WHERE statement_id = ?").arg(table));
        query.addBindValue(id);
        if (!run())
            return false;
    }

    for (qsizetype position = 0; position < statement.costs.size(); ++position) {
        const Cost &cost = statement.costs.at(position);
        query.prepare(QStringLiteral(
            "INSERT INTO cost (statement_id, position, name, cost_key, amount_cents, is_water)"
            " VALUES (?, ?, ?, ?, ?, ?)"));
        query.addBindValue(id);
        query.addBindValue(position);
        query.addBindValue(Format::cleaned(cost.name));
        query.addBindValue(keyName(cost.key));
        query.addBindValue(toVariant(cost.amountCents));
        query.addBindValue(cost.isWater);
        if (!run())
            return false;
    }

    for (auto it = statement.tenants.begin(); it != statement.tenants.end(); ++it) {
        query.prepare(QStringLiteral(
            "INSERT INTO tenant_values (statement_id, tenancy_id, heating_cents, water_milli,"
            " operating_prepaid_cents, heating_prepaid_cents) VALUES (?, ?, ?, ?, ?, ?)"));
        query.addBindValue(id);
        query.addBindValue(it.key());
        query.addBindValue(toVariant(it->heatingCents));
        query.addBindValue(toVariant(it->waterMilli));
        query.addBindValue(toVariant(it->operatingPrepaidCents));
        query.addBindValue(toVariant(it->heatingPrepaidCents));
        if (!run())
            return false;
    }

    for (auto it = statement.vacancies.begin(); it != statement.vacancies.end(); ++it) {
        const auto &[apartmentId, afterTenancyId] = it.key();
        query.prepare(QStringLiteral(
            "INSERT INTO vacancy_value (statement_id, apartment_id, after_tenancy_id,"
            " heating_cents) VALUES (?, ?, ?, ?)"));
        query.addBindValue(id);
        query.addBindValue(apartmentId);
        query.addBindValue(afterTenancyId.isEmpty() ? QVariant() : QVariant(afterTenancyId));
        query.addBindValue(it.value());
        if (!run())
            return false;
    }
    return true;
}

bool StatementRepository::writeVacantSince(const QHash<QString, QDate> &vacantSince)
{
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("UPDATE apartment SET vacant_since = ? WHERE id = ?"));
    for (auto it = vacantSince.begin(); it != vacantSince.end(); ++it) {
        query.addBindValue(it->isValid() ? QVariant(it->toString(Qt::ISODate)) : QVariant());
        query.addBindValue(it.key());
        if (!query.exec()) {
            m_error = query.lastError().text();
            return false;
        }
    }
    return true;
}

bool StatementRepository::remove(const QString &id)
{
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("DELETE FROM statement WHERE id = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}
