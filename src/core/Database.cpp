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
        {
            // Beträge in Cent, Verbrauch in Tausendstel-Kubikmetern. NULL = noch nicht eingetragen.
            QStringLiteral("CREATE TABLE statement ("
                           " id TEXT PRIMARY KEY NOT NULL,"
                           " house_id TEXT NOT NULL REFERENCES house(id) ON DELETE CASCADE,"
                           " year INTEGER NOT NULL,"
                           " water_milli INTEGER,"
                           " UNIQUE (house_id, year))"),
            QStringLiteral("CREATE TABLE cost ("
                           " statement_id TEXT NOT NULL REFERENCES statement(id) ON DELETE CASCADE,"
                           " position INTEGER NOT NULL,"
                           " name TEXT NOT NULL,"
                           " cost_key TEXT NOT NULL,"
                           " amount_cents INTEGER,"
                           " PRIMARY KEY (statement_id, position))"),
            QStringLiteral("CREATE TABLE tenant_values ("
                           " statement_id TEXT NOT NULL REFERENCES statement(id) ON DELETE CASCADE,"
                           " tenancy_id TEXT NOT NULL REFERENCES tenancy(id) ON DELETE CASCADE,"
                           " persons INTEGER,"
                           " heating_cents INTEGER,"
                           " water_milli INTEGER,"
                           " PRIMARY KEY (statement_id, tenancy_id))"),
            QStringLiteral("CREATE INDEX tenant_values_tenancy ON tenant_values(tenancy_id)"),
        },
        {
            // Die Personenzahl gehört zum Mieter und gilt ab einem Tag, nicht für ein ganzes Jahr.
            // tenancy.persons gilt ab dem Einzug, NULL = noch nicht eingetragen.
            QStringLiteral("ALTER TABLE tenancy ADD COLUMN persons INTEGER"),
            QStringLiteral("CREATE TABLE person_change ("
                           " tenancy_id TEXT NOT NULL REFERENCES tenancy(id) ON DELETE CASCADE,"
                           " from_date TEXT NOT NULL,"
                           " persons INTEGER NOT NULL,"
                           " PRIMARY KEY (tenancy_id, from_date))"),
            // Bisherige Jahreswerte: der älteste gilt ab Einzug, jeder abweichende ab Neujahr.
            QStringLiteral("UPDATE tenancy SET persons = (SELECT v.persons FROM tenant_values v"
                           " JOIN statement s ON s.id = v.statement_id"
                           " WHERE v.tenancy_id = tenancy.id AND v.persons IS NOT NULL"
                           " ORDER BY s.year LIMIT 1)"),
            QStringLiteral("INSERT INTO person_change (tenancy_id, from_date, persons)"
                           " SELECT v.tenancy_id, s.year || '-01-01', v.persons"
                           " FROM tenant_values v JOIN statement s ON s.id = v.statement_id"
                           " WHERE v.persons <> (SELECT w.persons FROM tenant_values w"
                           "  JOIN statement r ON r.id = w.statement_id"
                           "  WHERE w.tenancy_id = v.tenancy_id AND w.persons IS NOT NULL"
                           "  AND r.year < s.year ORDER BY r.year DESC LIMIT 1)"),
            QStringLiteral("ALTER TABLE tenant_values DROP COLUMN persons"),
        },
        {
            // Vorauszahlungen des ganzen Jahres in Cent. NULL = noch nicht eingetragen.
            QStringLiteral("ALTER TABLE tenant_values ADD COLUMN operating_prepaid_cents INTEGER"),
            QStringLiteral("ALTER TABLE tenant_values ADD COLUMN heating_prepaid_cents INTEGER"),
        },
        {
            // Für den Brief: Anrede („Herr“, „Frau“, „Familie“ oder leer) und Postanschrift,
            // falls sie von der des Hauses abweicht.
            QStringLiteral("ALTER TABLE tenancy ADD COLUMN salutation TEXT NOT NULL DEFAULT ''"),
            QStringLiteral("ALTER TABLE tenancy ADD COLUMN street TEXT NOT NULL DEFAULT ''"),
            QStringLiteral("ALTER TABLE tenancy ADD COLUMN town TEXT NOT NULL DEFAULT ''"),
            // Höchstens eine Zeile: ein Vermieter für alle Häuser.
            QStringLiteral("CREATE TABLE landlord ("
                           " id INTEGER PRIMARY KEY CHECK (id = 1),"
                           " name TEXT NOT NULL, street TEXT NOT NULL, postal_code TEXT NOT NULL,"
                           " city TEXT NOT NULL, phone TEXT NOT NULL, fax TEXT NOT NULL,"
                           " email TEXT NOT NULL, bank TEXT NOT NULL, iban TEXT NOT NULL,"
                           " bic TEXT NOT NULL)"),
        },
        {
            // Wasser ist der eine Posten, der im Formular einen eigenen Abschnitt hat. Der
            // Verbrauch des Hauses ergibt sich aus dem der Mieter und wird nicht mehr gespeichert.
            QStringLiteral("ALTER TABLE cost ADD COLUMN is_water INTEGER NOT NULL DEFAULT 0"),
            QStringLiteral("UPDATE cost SET is_water = 1"
                           " WHERE name LIKE 'wasser%' AND cost_key IN ('water', 'persons')"
                           " AND position = (SELECT min(c.position) FROM cost c"
                           "  WHERE c.statement_id = cost.statement_id AND c.name LIKE 'wasser%'"
                           "  AND c.cost_key IN ('water', 'persons'))"),
            QStringLiteral("ALTER TABLE statement DROP COLUMN water_milli"),
        },
        {
            // Gestaltung des Briefs, siehe LetterOptions.
            QStringLiteral("ALTER TABLE landlord ADD COLUMN classic INTEGER NOT NULL DEFAULT 0"),
            QStringLiteral("ALTER TABLE landlord ADD COLUMN qr_code INTEGER NOT NULL DEFAULT 1"),
            QStringLiteral("ALTER TABLE landlord ADD COLUMN explanation INTEGER NOT NULL DEFAULT 0"),
            QStringLiteral("ALTER TABLE landlord ADD COLUMN payment_days INTEGER NOT NULL DEFAULT 14"),
        },
        {
            // Vereinbarte Monatsbeträge in Cent, gültig ab from_month (JJJJ-MM-01); leer = ab
            // dem Einzug. ancillary_cents sind die ganzen Nebenkosten, heating_cents der Anteil
            // für Heizkosten darin. NULL = nicht eingetragen.
            QStringLiteral("CREATE TABLE payment ("
                           " tenancy_id TEXT NOT NULL REFERENCES tenancy(id) ON DELETE CASCADE,"
                           " from_month TEXT NOT NULL,"
                           " rent_cents INTEGER,"
                           " garage_cents INTEGER,"
                           " ancillary_cents INTEGER,"
                           " heating_cents INTEGER,"
                           " PRIMARY KEY (tenancy_id, from_month))"),
            // Bestätigte Abweichungen, siehe DeviationRepository. Gespeichert sind die Beträge,
            // für die die Bestätigung gilt.
            QStringLiteral("CREATE TABLE cleared_deviation ("
                           " statement_id TEXT NOT NULL REFERENCES statement(id) ON DELETE CASCADE,"
                           " tenancy_id TEXT NOT NULL REFERENCES tenancy(id) ON DELETE CASCADE,"
                           " operating_cents INTEGER,"
                           " heating_cents INTEGER,"
                           " agreed_operating_cents INTEGER NOT NULL,"
                           " agreed_heating_cents INTEGER NOT NULL,"
                           " PRIMARY KEY (statement_id, tenancy_id))"),
            QStringLiteral("CREATE INDEX cleared_deviation_tenancy"
                           " ON cleared_deviation(tenancy_id)"),
        },
        {
            // Wasserstände, eine Liste je Haus und Jahr. Ein Zähler steht in der Liste jedes
            // Jahres, in dem es ihn gibt, immer mit derselben meter_id.
            QStringLiteral("CREATE TABLE water_sheet ("
                           " id TEXT PRIMARY KEY NOT NULL,"
                           " house_id TEXT NOT NULL REFERENCES house(id) ON DELETE CASCADE,"
                           " year INTEGER NOT NULL,"
                           " UNIQUE (house_id, year))"),
            QStringLiteral("CREATE TABLE water_meter ("
                           " sheet_id TEXT NOT NULL REFERENCES water_sheet(id) ON DELETE CASCADE,"
                           " meter_id TEXT NOT NULL,"
                           " apartment_id TEXT NOT NULL REFERENCES apartment(id) ON DELETE CASCADE,"
                           " position INTEGER NOT NULL,"
                           " name TEXT NOT NULL,"
                           " number TEXT NOT NULL,"
                           " PRIMARY KEY (sheet_id, meter_id))"),
            QStringLiteral("CREATE INDEX water_meter_apartment ON water_meter(apartment_id)"),
            // Stände in Tausendstel-Kubikmetern. start_milli ist NULL, wenn der letzte
            // abgelesene Stand gilt, end_milli, wenn noch nicht abgelesen wurde.
            QStringLiteral("CREATE TABLE water_reading ("
                           " sheet_id TEXT NOT NULL,"
                           " meter_id TEXT NOT NULL,"
                           " tenancy_id TEXT NOT NULL REFERENCES tenancy(id) ON DELETE CASCADE,"
                           " start_milli INTEGER,"
                           " end_milli INTEGER,"
                           " PRIMARY KEY (sheet_id, meter_id, tenancy_id),"
                           " FOREIGN KEY (sheet_id, meter_id)"
                           "  REFERENCES water_meter(sheet_id, meter_id) ON DELETE CASCADE)"),
            QStringLiteral("CREATE INDEX water_reading_tenancy ON water_reading(tenancy_id)"),
            // Bestätigte Anfangsstände. Ohne Verweis auf water_meter, weil dessen Zeilen bei
            // jedem Speichern neu geschrieben werden.
            QStringLiteral("CREATE TABLE cleared_reading ("
                           " sheet_id TEXT NOT NULL REFERENCES water_sheet(id) ON DELETE CASCADE,"
                           " meter_id TEXT NOT NULL,"
                           " tenancy_id TEXT NOT NULL REFERENCES tenancy(id) ON DELETE CASCADE,"
                           " start_milli INTEGER NOT NULL,"
                           " previous_milli INTEGER NOT NULL,"
                           " PRIMARY KEY (sheet_id, meter_id, tenancy_id))"),
            QStringLiteral("CREATE INDEX cleared_reading_tenancy ON cleared_reading(tenancy_id)"),
            // Auch der Verbrauch kann jetzt abweichen, dann ohne vereinbarte Beträge.
            QStringLiteral("CREATE TABLE cleared_new ("
                           " statement_id TEXT NOT NULL REFERENCES statement(id) ON DELETE CASCADE,"
                           " tenancy_id TEXT NOT NULL REFERENCES tenancy(id) ON DELETE CASCADE,"
                           " operating_cents INTEGER,"
                           " heating_cents INTEGER,"
                           " water_milli INTEGER,"
                           " agreed_operating_cents INTEGER,"
                           " agreed_heating_cents INTEGER,"
                           " metered_milli INTEGER,"
                           " PRIMARY KEY (statement_id, tenancy_id))"),
            QStringLiteral("INSERT INTO cleared_new (statement_id, tenancy_id, operating_cents,"
                           " heating_cents, agreed_operating_cents, agreed_heating_cents)"
                           " SELECT statement_id, tenancy_id, operating_cents, heating_cents,"
                           " agreed_operating_cents, agreed_heating_cents FROM cleared_deviation"),
            QStringLiteral("DROP TABLE cleared_deviation"),
            QStringLiteral("ALTER TABLE cleared_new RENAME TO cleared_deviation"),
            QStringLiteral("CREATE INDEX cleared_deviation_tenancy"
                           " ON cleared_deviation(tenancy_id)"),
        },
        {
            // Jede Wohnung hat eine Nummer, eindeutig im Haus. position ist NULL, solange die
            // Nummern die Reihenfolge bestimmen, sonst der Platz in der eigenen Reihenfolge.
            QStringLiteral("ALTER TABLE apartment ADD COLUMN number INTEGER NOT NULL DEFAULT 0"),
            QStringLiteral("ALTER TABLE apartment ADD COLUMN position INTEGER"),
            // Bisher war nach dem Namen sortiert: Zahlen am Anfang und am Ende zählen als Zahl.
            QStringLiteral("UPDATE apartment SET number = n.number FROM ("
                           " SELECT id, row_number() OVER (PARTITION BY house_id ORDER BY"
                           "  name GLOB '[0-9]*' DESC, CAST(name AS INTEGER),"
                           "  rtrim(name, '0123456789') COLLATE NOCASE,"
                           "  CAST(substr(name, length(rtrim(name, '0123456789')) + 1) AS INTEGER),"
                           "  id) AS number FROM apartment) AS n"
                           " WHERE n.id = apartment.id"),
            QStringLiteral("CREATE UNIQUE INDEX apartment_number ON apartment(house_id, number)"),
        },
        {
            // Dasselbe für die Häuser.
            QStringLiteral("ALTER TABLE house ADD COLUMN number INTEGER NOT NULL DEFAULT 0"),
            QStringLiteral("ALTER TABLE house ADD COLUMN position INTEGER"),
            QStringLiteral("UPDATE house SET number = n.number FROM ("
                           " SELECT id, row_number() OVER (ORDER BY"
                           "  name GLOB '[0-9]*' DESC, CAST(name AS INTEGER),"
                           "  rtrim(name, '0123456789') COLLATE NOCASE,"
                           "  CAST(substr(name, length(rtrim(name, '0123456789')) + 1) AS INTEGER),"
                           "  id) AS number FROM house) AS n"
                           " WHERE n.id = house.id"),
            QStringLiteral("CREATE UNIQUE INDEX house_number ON house(number)"),
        },
        {
            // Titel für den Brief („Dr.“, „Prof.“, „Prof. Dr.“ oder leer).
            QStringLiteral("ALTER TABLE tenancy ADD COLUMN title TEXT NOT NULL DEFAULT ''"),
        },
        {
            // Heizkosten, die der Messdienst für einen Leerstand berechnet. after_tenancy_id ist
            // der Mieter, der in dem Jahr davor ausgezogen ist, NULL = leer seit dem 1. Januar.
            QStringLiteral("CREATE TABLE vacancy_value ("
                           " statement_id TEXT NOT NULL REFERENCES statement(id) ON DELETE CASCADE,"
                           " apartment_id TEXT NOT NULL REFERENCES apartment(id) ON DELETE CASCADE,"
                           " after_tenancy_id TEXT REFERENCES tenancy(id) ON DELETE CASCADE,"
                           " heating_cents INTEGER NOT NULL)"),
            QStringLiteral("CREATE UNIQUE INDEX vacancy_value_key ON vacancy_value"
                           "(statement_id, apartment_id, ifnull(after_tenancy_id, ''))"),
            QStringLiteral("CREATE INDEX vacancy_value_apartment ON vacancy_value(apartment_id)"),
            QStringLiteral("CREATE INDEX vacancy_value_tenancy ON vacancy_value(after_tenancy_id)"),
        },
        {
            // Ab wann feststeht, dass die Wohnung bis zu ihrem ersten Mieter leer stand.
            // NULL = nicht bekannt, vielleicht fehlt nur ein früherer Mieter.
            QStringLiteral("ALTER TABLE apartment ADD COLUMN vacant_since TEXT"),
        },
        {
            // Hauptwasseruhren des Hauses. Spalten wie bei water_meter und water_reading.
            QStringLiteral("CREATE TABLE main_meter ("
                           " sheet_id TEXT NOT NULL REFERENCES water_sheet(id) ON DELETE CASCADE,"
                           " meter_id TEXT NOT NULL,"
                           " position INTEGER NOT NULL,"
                           " name TEXT NOT NULL,"
                           " number TEXT NOT NULL,"
                           " start_milli INTEGER,"
                           " end_milli INTEGER,"
                           " PRIMARY KEY (sheet_id, meter_id))"),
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

int Database::latestVersion()
{
    return static_cast<int>(migrations().size());
}

void Database::close()
{
    m_ready = false;
    connection().close();
}

bool Database::open(const QString &filePath, const std::function<bool(bool)> &prepare)
{
    m_ready = false;
    m_error.clear();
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
    query.finish();
    m_ready = migrate(prepare);
    return m_ready;
}

bool Database::migrate(const std::function<bool(bool)> &prepare)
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

    if (prepare && !prepare(version > 0 && version < latestVersion()))
        return false;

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
