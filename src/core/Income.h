#pragma once

#include "ApartmentRepository.h"
#include "TenancyRepository.h"

#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

class Database;

// Vereinbarte Einnahmen eines Hauses in einem Monat und im ganzen Jahr, nach den Monatsbeträgen
// der Mieter. Jeder angefangene Monat zählt voll, wie bei den Vorauszahlungen.
namespace Income {

// Eine Wohnung mit ihrem Mieter. Bei einem Mieterwechsel mitten im Monat steht sie zweimal da.
struct Line
{
    Apartment apartment;
    std::optional<Tenancy> tenancy; // leer, wenn die Wohnung in dem Monat nicht vermietet ist
    Payment payment;                // was in dem Monat gilt; ohne Beträge, wenn sie fehlen
    std::optional<Payment> next;    // die nächste Änderung danach
    QString vacantText = {};        // steht statt des Mieters da, siehe Billing::vacantText

    // Kaltmiete je m², gerundet. Leer, wenn Miete oder Wohnfläche fehlt.
    std::optional<qint64> centsPerSquareMeter() const;
    // Was sich mit next ändert, z. B. „ab 11.2026: Kaltmiete 520,00 €“. Leer ohne Änderung.
    QString nextText() const;
};

struct Sum
{
    qint64 rentCents = 0;
    qint64 garageCents = 0;
    qint64 ancillaryCents = 0;

    void add(const Payment &payment);
    qint64 totalCents() const { return rentCents + garageCents + ancillaryCents; }
};

struct Result
{
    QDate month; // Monatserster
    QList<Line> lines; // nach Wohnung, dann nach Einzug
    int areaCenti = 0; // alle Wohnungen zusammen
    Sum monthSum;
    Sum yearSum; // die zwölf Monate des Jahres, jeder mit seinen eigenen Beträgen
    QStringList problems;
};

// Miete und Garage der Mieter, die an dem Tag dort wohnen, auf zwölf Monate hochgerechnet. Anders
// als yearSum zählen weder Leerstand noch Änderungen in anderen Monaten.
struct Yearly
{
    qint64 cents = 0;
    bool complete = true; // sonst fehlt bei einem Mieter die Miete
};

Yearly yearly(const QDate &day, const QList<Tenancy> &tenancies);

Result evaluate(const QDate &day, const QList<Apartment> &apartments,
                const QList<Tenancy> &tenancies);

// std::nullopt bei einem Datenbankfehler, der dann in error steht.
std::optional<Result> load(Database &database, const QString &houseId, const QDate &day,
                           QString &error);

} // namespace Income
