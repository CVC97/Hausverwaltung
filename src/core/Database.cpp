#include "Database.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QUuid>

namespace {

// Jeder Eintrag hebt das Schema um eine Version an (gespeichert in PRAGMA user_version).
// Ausgelieferte Einträge nie ändern, nur neue anhängen.
const QList<QStringList> &migrations()
{
    static const QList<QStringList> list = {
        {
            QStringLiteral("CREATE TABLE house ("
                           " id TEXT PRIMARY KEY NOT NULL,"
                           " name TEXT NOT NULL,"
                           " street TEXT NOT NULL DEFAULT '',"
                           " postal_code TEXT NOT NULL DEFAULT '',"
                           " city TEXT NOT NULL DEFAULT '')"),
        },
        {
            // area_centi: Wohnfläche in Hundertstel-Quadratmetern, NULL = noch nicht eingetragen.
            QStringLiteral("CREATE TABLE apartment ("
                           " id TEXT PRIMARY KEY NOT NULL,"
                           " house_id TEXT NOT NULL REFERENCES house(id) ON DELETE CASCADE,"
                           " name TEXT NOT NULL,"
                           " area_centi INTEGER)"),
            QStringLiteral("CREATE INDEX apartment_house ON apartment(house_id)"),
            // Datumswerte als JJJJ-MM-TT. end_date ist der letzte Miettag, NULL = läuft noch.
            QStringLiteral("CREATE TABLE tenancy ("
                           " id TEXT PRIMARY KEY NOT NULL,"
                           " apartment_id TEXT NOT NULL REFERENCES apartment(id) ON DELETE CASCADE,"
                           " tenant TEXT NOT NULL,"
                           " start_date TEXT NOT NULL,"
                           " end_date TEXT)"),
            QStringLiteral("CREATE INDEX tenancy_apartment ON tenancy(apartment_id)"),
        },
    };
    return list;
}

} // namespace

Database::Database()
    : m_connectionName(QUuid::createUuid().toString())
{
    QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
}

Database::~Database()
{
    connection().close();
    QSqlDatabase::removeDatabase(m_connectionName);
}

QSqlDatabase Database::connection() const
{
    return QSqlDatabase::database(m_connectionName, false);
}

bool Database::open(const QString &filePath)
{
    QSqlDatabase db = connection();
    db.setDatabaseName(filePath);
    if (!db.open()) {
        m_error = db.lastError().text();
        return false;
    }
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("PRAGMA foreign_keys = ON"))) {
        m_error = query.lastError().text();
        return false;
    }
    return migrate();
}

bool Database::migrate()
{
    QSqlDatabase db = connection();
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("PRAGMA user_version")) || !query.next()) {
        m_error = query.lastError().text();
        return false;
    }
    const int version = query.value(0).toInt();
    query.finish();

    if (version > migrations().size()) {
        m_error = QStringLiteral("Die Daten stammen aus einer neueren Programmversion. "
                                 "Bitte das Programm aktualisieren.");
        return false;
    }

    for (int next = version; next < migrations().size(); ++next) {
        if (!db.transaction()) {
            m_error = db.lastError().text();
            return false;
        }
        QStringList statements = migrations().at(next);
        statements << QStringLiteral("PRAGMA user_version = %1").arg(next + 1);
        for (const QString &statement : std::as_const(statements)) {
            if (!query.exec(statement)) {
                m_error = query.lastError().text();
                db.rollback();
                return false;
            }
        }
        if (!db.commit()) {
            m_error = db.lastError().text();
            db.rollback();
            return false;
        }
    }
    return true;
}
