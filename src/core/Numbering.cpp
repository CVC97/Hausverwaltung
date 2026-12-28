#include "Numbering.h"

#include "Database.h"

#include <QSqlError>
#include <QSqlQuery>

Numbering::Numbering(Database &database, const QString &table, const QString &parentColumn,
                     const QString &parentId)
    : m_database(database)
    , m_table(table)
    , m_condition(parentColumn.isEmpty() ? QStringLiteral("? = ''") // gilt für jede Zeile
                                         : parentColumn + QStringLiteral(" = ?"))
    , m_parentId(parentColumn.isEmpty() ? QStringLiteral("") : parentId)
{
}

QString Numbering::orderBy(const QString &alias)
{
    return QStringLiteral("%1.position IS NULL, %1.position, %1.number").arg(alias);
}

std::optional<int> Numbering::next()
{
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("SELECT coalesce(max(number), 0) + 1 FROM %1 WHERE %2")
                      .arg(m_table, m_condition));
    query.addBindValue(m_parentId);
    if (!query.exec() || !query.next()) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    return query.value(0).toInt();
}

std::optional<int> Numbering::claim(int number, const QString &id, const QString &missingText,
                                    const QString &takenText)
{
    if (id.isEmpty() && number == 0)
        return next();
    if (number <= 0) {
        m_error = missingText;
        return std::nullopt;
    }
    QSqlQuery query(m_database.connection());
    query.prepare(QStringLiteral("SELECT id, name FROM %1 WHERE %2 AND number = ?")
                      .arg(m_table, m_condition));
    query.addBindValue(m_parentId);
    query.addBindValue(number);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return std::nullopt;
    }
    if (query.next() && query.value(0).toString() != id) {
        m_error = takenText.arg(QString::number(number), query.value(1).toString());
        return std::nullopt;
    }
    return number;
}

bool Numbering::setOrder(const QStringList &ids)
{
    QSqlDatabase db = m_database.connection();
    QSqlQuery query(db);
    query.prepare(QStringLiteral("SELECT id FROM %1 WHERE %2 ORDER BY number")
                      .arg(m_table, m_condition));
    query.addBindValue(m_parentId);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    QStringList byNumber;
    while (query.next())
        byNumber.append(query.value(0).toString());
    query.finish();

    if (!db.transaction()) {
        m_error = db.lastError().text();
        return false;
    }
    const auto failed = [&](const QString &error) {
        m_error = error;
        query.finish();
        db.rollback();
        return false;
    };
    query.prepare(QStringLiteral("UPDATE %1 SET position = NULL WHERE %2")
                      .arg(m_table, m_condition));
    query.addBindValue(m_parentId);
    if (!query.exec())
        return failed(query.lastError().text());
    if (ids != byNumber) {
        query.prepare(QStringLiteral("UPDATE %1 SET position = ? WHERE id = ? AND %2")
                          .arg(m_table, m_condition));
        for (qsizetype i = 0; i < ids.size(); ++i) {
            query.bindValue(0, i + 1);
            query.bindValue(1, ids.at(i));
            query.bindValue(2, m_parentId);
            if (!query.exec())
                return failed(query.lastError().text());
            if (query.numRowsAffected() != 1)
                return failed(QStringLiteral("Ein Eintrag der Liste ist nicht mehr vorhanden."));
        }
    }
    query.finish();
    if (!db.commit())
        return failed(db.lastError().text());
    return true;
}

bool Numbering::renumber()
{
    QSqlDatabase db = m_database.connection();
    QSqlQuery query(db);
    if (!db.transaction()) {
        m_error = db.lastError().text();
        return false;
    }
    // Erst negativ, weil es unterwegs keine Nummer doppelt geben darf.
    const QStringList statements{
        QStringLiteral("UPDATE %1 SET number = -n.place FROM (SELECT id, row_number() OVER"
                       " (ORDER BY %3) AS place FROM %1 WHERE %2) AS n WHERE n.id = %1.id")
            .arg(m_table, m_condition, orderBy(m_table)),
        QStringLiteral("UPDATE %1 SET number = -number, position = NULL WHERE %2")
            .arg(m_table, m_condition)};
    for (const QString &statement : statements) {
        query.prepare(statement);
        query.addBindValue(m_parentId);
        if (!query.exec()) {
            m_error = query.lastError().text();
            query.finish();
            db.rollback();
            return false;
        }
    }
    query.finish();
    if (!db.commit()) {
        m_error = db.lastError().text();
        db.rollback();
        return false;
    }
    return true;
}
