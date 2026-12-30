#pragma once

#include "ApartmentRepository.h"
#include "Statement.h"
#include "TenancyRepository.h"

#include <QStringList>

// Verteilt die Kosten eines Hauses auf seine Mieter.
//
// Jeder Anteil wird kaufmännisch auf Cent gerundet, damit Mieter ihn nachrechnen können.
// Was nicht auf Mieter entfällt (Leerstand, Rundung), bleibt beim Vermieter.
namespace Billing {

struct Line
{
    Cost cost;
    // Anteil des Mieters und Gesamtmenge in der Einheit des Schlüssels: Wohnungen,
    // Hundertstel-m², Personentage, Tausendstel-m³ oder Cent. Nur gültig, wenn missing leer ist.
    // Bei Wohneinheit und Wohnfläche kommt der Anteil der Tage noch hinzu.
    qint64 share = 0;
    qint64 total = 0;
    qint64 amountCents = 0;
    QString missing; // welche Angabe zur Berechnung fehlt
};

// Zeitraum innerhalb des Jahres, in dem sich die Personenzahl nicht ändert.
struct PersonSpan
{
    int persons = 0;
    int days = 0;
};

// Vorauszahlungen eines Mieters für ein Jahr.
struct Prepaid
{
    qint64 operatingCents = 0;
    qint64 heatingCents = 0;
};

struct Share
{
    Tenancy tenancy;
    QString apartmentName;
    int apartmentNumber = 0;
    QDate from; // Zeitraum des Mieters innerhalb des Jahres
    QDate to;
    int days = 0;
    QList<PersonSpan> spans; // leer, wenn die Personenzahl fehlt
    QList<Line> lines;
    qint64 sumCents = 0; // ohne Posten, bei denen etwas fehlt
    bool complete = true;    // ob alle Posten berechnet sind
    // In der Abrechnung eingetragen, sonst nach den Monatsbeträgen.
    std::optional<qint64> operatingPrepaidCents;
    std::optional<qint64> heatingPrepaidCents;
    std::optional<Prepaid> agreed; // nach den Monatsbeträgen
    // Verbrauch: eingetragen, sonst nach den Wasserständen.
    std::optional<qint64> waterMilli;
    std::optional<qint64> meteredMilli; // nach den Wasserständen

    // Positiv: Nachzahlung, negativ: Guthaben. Leer, solange dafür noch etwas fehlt.
    std::optional<qint64> balanceCents() const
    {
        if (!complete || !operatingPrepaidCents || !heatingPrepaidCents)
            return std::nullopt;
        return sumCents - *operatingPrepaidCents - *heatingPrepaidCents;
    }
};

// Zeitraum, in dem eine Wohnung nicht vermietet ist.
struct Vacancy
{
    QString afterTenancyId; // wer davor ausgezogen ist, leer am Anfang des Zeitraums
    QDate from;
    std::optional<QDate> to; // leer, solange kein neuer Mieter eingetragen ist
};

// Leerstand im Jahr der Abrechnung. Seine Heizkosten trägt der Vermieter.
struct VacantShare
{
    QString apartmentId;
    QString apartmentName;
    int apartmentNumber = 0;
    Vacancy vacancy; // to ist immer gesetzt
    std::optional<qint64> heatingCents;
    // Die Zeit vor dem ersten Mieter, der je eingetragen wurde. Ob die Wohnung da wirklich leer
    // stand, muss jemand bestätigen: Fehlt nur ein früherer Mieter, zahlen die anderen zu viel.
    bool beforeFirst = false;
    bool confirmed = true;
    qsizetype position = 0; // steht vor dem Mieter mit diesem Platz in Result::shares

    VacancyKey key() const { return {apartmentId, vacancy.afterTenancyId}; }
};

struct Result
{
    QDate from;
    QDate to;
    int days = 0;
    QList<Share> shares; // nach Wohnung, dann nach Einzug
    QList<VacantShare> vacancies; // in derselben Reihenfolge
    qint64 totalCents = 0;
    qint64 distributedCents = 0;
    QStringList problems; // fehlende oder widersprüchliche Angaben, ohne Wiederholungen
};

// Bezeichnung des Verteilungsschlüssels für Oberfläche und Brief.
QString keyText(CostKey key);

// Ob das Mietverhältnis in dem Jahr mindestens einen Tag besteht.
bool inYear(const Tenancy &tenancy, int year);

// Alle, die in dem Jahr in der Wohnung gewohnt haben, nach Einzug.
QList<Tenancy> inYear(const QList<Tenancy> &tenancies, const QString &apartmentId, int year);

// Die Lücken zwischen den Mietern einer Wohnung, die älteste zuerst. Ohne to reicht der
// Zeitraum unbegrenzt in die Zukunft.
QList<Vacancy> vacancies(QList<Tenancy> tenancies, const QDate &from,
                         const std::optional<QDate> &to = {});

// Ob an dem Tag schon einmal jemand in der Wohnung gewohnt hat.
bool everRented(const QList<Tenancy> &tenancies, const QString &apartmentId, const QDate &day);

// Was statt eines Mieters dasteht, wenn die Wohnung an dem Tag nicht vermietet ist: „LEERSTAND“,
// oder „KEIN MIETER EINGETRAGEN“ vor dem ersten Mieter, solange das niemand bestätigt hat.
QString vacantText(bool confirmed);
QString vacantText(const Apartment &apartment, const QList<Tenancy> &tenancies, const QDate &day);

// Summe der Monatsbeträge im Jahr. Jeder angefangene Monat zählt voll. Leer, wenn für einen
// Monat die Nebenkosten oder deren Aufteilung fehlen.
std::optional<Prepaid> agreedPrepaid(const Tenancy &tenancy, int year);

// metered ist der Verbrauch nach den Wasserständen, siehe WaterRepository::consumption.
Result calculate(const Statement &statement, const QList<Apartment> &apartments,
                 const QList<Tenancy> &tenancies, const QHash<QString, qint64> &metered = {});

} // namespace Billing
