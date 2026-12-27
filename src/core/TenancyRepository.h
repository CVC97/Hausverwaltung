#pragma once

#include <QDate>
#include <QList>
#include <QString>

#include <optional>

class Database;

// Ab diesem Tag wohnen so viele Personen in der Wohnung.
struct PersonChange
{
    QDate from;
    int persons = 0;
};

struct Tenancy
{
    QString id; // UUID, wird beim Anlegen vergeben
    QString apartmentId;
    QString tenant;
    QDate start;
    std::optional<QDate> end; // letzter Miettag; leer, solange das Mietverhältnis läuft
    std::optional<int> persons = {}; // ab dem Einzug
    QList<PersonChange> changes = {}; // spätere Änderungen, die älteste zuerst
    QString salutation = {}; // „Herr“, „Frau“, „Familie“ oder leer
    QString street = {};     // Postanschrift, leer = Anschrift des Hauses
    QString town = {};       // Postleitzahl und Ort dazu
};

class TenancyRepository
{
public:
    explicit TenancyRepository(Database &database) : m_database(database) {}

    // Das neueste Mietverhältnis zuerst.
    std::optional<QList<Tenancy>> ofApartment(const QString &apartmentId);

    // Alle Mietverhältnisse in einem Haus, das neueste zuerst.
    std::optional<QList<Tenancy>> ofHouse(const QString &houseId);

    // Ohne ID wird neu angelegt (und die ID vergeben), sonst geändert.
    // Lehnt Zeiträume ab, die sich mit einem anderen Mietverhältnis der Wohnung überschneiden.
    bool save(Tenancy &tenancy);

    bool remove(const QString &id);

    QString errorString() const { return m_error; }

private:
    // condition enthält genau einen Platzhalter für value.
    std::optional<QList<Tenancy>> select(const QString &condition, const QString &value);
    bool checkPersons(const Tenancy &tenancy);
    bool checkOverlap(const Tenancy &tenancy);
    bool write(const Tenancy &tenancy, const QString &id, bool isNew);

    Database &m_database;
    QString m_error;
};
