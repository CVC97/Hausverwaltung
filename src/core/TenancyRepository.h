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

// Vereinbarte Beträge für jeden Monat, bis zur nächsten Änderung.
struct Payment
{
    QDate from; // Monatserster; ungültig = ab dem Einzug
    std::optional<qint64> rentCents = {};
    std::optional<qint64> garageCents = {};
    std::optional<qint64> ancillaryCents = {}; // Nebenkosten zusammen
    std::optional<qint64> heatingCents = {};   // davon Heizkosten, der Rest sind Betriebskosten

    bool isEmpty() const
    {
        return !rentCents && !garageCents && !ancillaryCents && !heatingCents;
    }
    qint64 totalCents() const // was der Mieter im Monat überweist
    {
        return rentCents.value_or(0) + garageCents.value_or(0) + ancillaryCents.value_or(0);
    }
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
    QString salutation = {}; // „Herr“, „Frau“, „Familie“, „Damen und Herren“ (Firma) oder leer
    QString title = {};      // „Dr.“, „Prof.“, „Prof. Dr.“ oder leer
    QString street = {};     // Postanschrift, leer = Anschrift des Hauses
    QString town = {};       // Postleitzahl und Ort dazu
    QList<Payment> payments = {}; // die älteste zuerst

    // Was in dem Monat gilt, zu dem der Tag gehört; nullptr, wenn dafür nichts eingetragen ist.
    const Payment *paymentAt(const QDate &day) const;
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
    bool checkPayments(const Tenancy &tenancy);
    bool checkOverlap(const Tenancy &tenancy);
    bool write(const Tenancy &tenancy, const QString &id, bool isNew);

    Database &m_database;
    QString m_error;
};
