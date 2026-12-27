#pragma once

#include <QList>
#include <QString>

#include <optional>

class Database;

struct House
{
    QString id; // UUID, wird beim Anlegen vergeben
    QString name;
    QString street;
    QString postalCode;
    QString city;

    // Nur beim Lesen gefüllt.
    int apartmentCount = 0;
    int tenancyCount = 0;
    int statementCount = 0;
};

// Einzige Stelle, an der Häuser aus der Datenbank gelesen oder geschrieben werden.
class HouseRepository
{
public:
    explicit HouseRepository(Database &database) : m_database(database) {}

    // Nach Name sortiert; std::nullopt bei einem Datenbankfehler.
    std::optional<QList<House>> all();

    // Ohne ID wird neu angelegt (und die ID vergeben), sonst geändert.
    bool save(House &house);

    // Löscht auch alle Wohnungen, Mietverhältnisse und Abrechnungen des Hauses.
    bool remove(const QString &id);

    QString errorString() const { return m_error; }

private:
    Database &m_database;
    QString m_error;
};
