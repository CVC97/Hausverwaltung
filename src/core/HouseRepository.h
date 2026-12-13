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
};

// Einzige Stelle, an der Häuser aus der Datenbank gelesen oder geschrieben werden.
class HouseRepository
{
public:
    explicit HouseRepository(Database &database) : m_database(database) {}

    // Alphabetisch nach Name; std::nullopt bei einem Datenbankfehler.
    std::optional<QList<House>> all();

    // Vergibt die ID und speichert. Ein leerer Name wird abgelehnt.
    bool add(House &house);

    QString errorString() const { return m_error; }

private:
    Database &m_database;
    QString m_error;
};
