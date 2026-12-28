#pragma once

#include "Numbering.h"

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
    int number = 0; // eindeutig; 0 beim Anlegen = die nächste freie

    // Nur beim Lesen gefüllt.
    int apartmentCount = 0;
    int tenancyCount = 0;
    int statementCount = 0;
    int waterSheetCount = 0;
};

// Einzige Stelle, an der Häuser aus der Datenbank gelesen oder geschrieben werden.
class HouseRepository
{
public:
    explicit HouseRepository(Database &database) : m_database(database) {}

    // In der Reihenfolge, die numbering() festlegt; std::nullopt bei einem Datenbankfehler.
    std::optional<QList<House>> all();

    // Ohne ID wird neu angelegt (und die ID vergeben), sonst geändert.
    bool save(House &house);

    // Nummern und Reihenfolge aller Häuser.
    Numbering numbering();

    // Löscht auch alles, was zum Haus gehört.
    bool remove(const QString &id);

    QString errorString() const { return m_error; }

private:
    Database &m_database;
    QString m_error;
};
