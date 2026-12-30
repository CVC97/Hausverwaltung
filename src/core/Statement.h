#pragma once

#include <QHash>
#include <QList>
#include <QString>

#include <optional>
#include <utility>

// Verteilungsschlüssel: wonach ein Posten auf die Mieter verteilt wird.
enum class CostKey {
    Unit,    // Wohneinheit, tagesgenau
    Area,    // Wohnfläche, tagesgenau
    Persons, // Personen × Tage
    Water,   // Kaltwasserzähler
    Heating, // fertiger Betrag je Mieter vom Messdienst
};

struct Cost
{
    QString name;
    CostKey key = CostKey::Unit;
    std::optional<qint64> amountCents; // leer, solange die Rechnung noch fehlt
    // Der Wasserposten, höchstens einer je Abrechnung. Je nach Haus wird er nach Personen
    // oder nach Wasserzählern verteilt.
    bool isWater = false;
};

// Angaben zu einem Mieter, die nur für ein Jahr gelten.
struct TenantValues
{
    std::optional<qint64> heatingCents = {}; // aus der Einzelabrechnung des Messdienstes
    // Verbrauch in Tausendstel-Kubikmetern, nur wenn er vom Ergebnis der Wasserstände abweicht
    // oder es dort keins gibt.
    std::optional<qint64> waterMilli = {};
    // Vorauszahlungen für das ganze Jahr, nur wenn sie von den Monatsbeträgen des Mieters
    // abweichen oder es dort keine gibt; 0, wenn nichts vorausgezahlt wurde.
    std::optional<qint64> operatingPrepaidCents = {};
    std::optional<qint64> heatingPrepaidCents = {};
};

// Ein Leerstand innerhalb eines Jahres: die Wohnung und der Mieter, der davor ausgezogen ist,
// leer, wenn die Wohnung schon am 1. Januar leer stand. Ohne Datum, damit eine spätere Korrektur
// von Einzug oder Auszug die eingetragenen Beträge nicht verwaist.
using VacancyKey = std::pair<QString, QString>;

// Abrechnung eines Hauses für ein Kalenderjahr.
struct Statement
{
    QString id; // UUID, wird beim Anlegen vergeben
    QString houseId;
    int year = 0;
    QList<Cost> costs;
    QHash<QString, TenantValues> tenants; // Schlüssel: ID des Mietverhältnisses
    // Heizkosten in Cent, die der Messdienst für einen Leerstand berechnet.
    QHash<VacancyKey, qint64> vacancies;
};
