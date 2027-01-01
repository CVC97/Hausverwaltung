#pragma once

#include "ApartmentRepository.h"
#include "TenancyRepository.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

// Stände eines Zählers für einen Mieter, in Tausendstel-Kubikmetern.
struct WaterReading
{
    // Nur, wenn er vom letzten abgelesenen Stand abweicht oder es davor keinen gibt.
    std::optional<qint64> startMilli = {};
    std::optional<qint64> endMilli = {}; // am Jahresende oder beim Auszug
};

struct WaterMeter
{
    QString id; // UUID, in allen Jahren dieselbe
    QString apartmentId;
    QString name;   // „Bad“, „Keller“
    QString number; // Zählernummer
    QHash<QString, WaterReading> readings = {}; // Schlüssel: ID des Mietverhältnisses
};

// Hauptwasseruhr des Hauses. Meist gibt es eine, nach einem Tausch in dem Jahr zwei.
struct MainMeter
{
    QString id; // UUID, in allen Jahren dieselbe
    QString name;
    QString number;
    WaterReading reading = {};
};

// Wasserstände eines Hauses für ein Kalenderjahr.
struct WaterSheet
{
    QString id; // UUID, wird beim Anlegen vergeben
    QString houseId;
    int year = 0;
    QList<WaterMeter> meters;
    QList<MainMeter> mainMeters = {};
};

// Berechnet aus den Ständen, was jeder Mieter verbraucht hat.
namespace Water {

struct Line
{
    QString meterId;
    QString name;
    QString number;
    std::optional<qint64> startMilli;    // eingetragen, sonst der letzte abgelesene
    std::optional<qint64> previousMilli; // der letzte abgelesene: vom Vormieter oder Vorjahr
    std::optional<qint64> endMilli;

    bool tooLow() const { return startMilli && endMilli && *endMilli < *startMilli; }
    std::optional<qint64> consumption() const
    {
        return startMilli && endMilli && !tooLow() ? std::optional(*endMilli - *startMilli)
                                                   : std::nullopt;
    }
};

struct Share
{
    Tenancy tenancy;
    QString apartmentName;
    QDate from; // Zeitraum des Mieters innerhalb des Jahres
    QDate to;
    QList<Line> lines;               // ein Eintrag je Zähler der Wohnung
    std::optional<qint64> sumMilli = {}; // leer, solange etwas fehlt
    int apartmentNumber = 0;
};

struct Result
{
    QList<Share> shares; // nach Wohnung, dann nach Einzug
    qint64 totalMilli = 0;
    QStringList problems;
    // Hauptwasseruhren, nur zum Vergleich: Fehlt dort etwas, ist das kein Problem.
    QList<Line> mainLines = {};
    std::optional<qint64> mainMilli = {}; // leer, solange ein Stand fehlt oder nicht stimmt
};

// previous sind die Stände des Vorjahres, nullptr, wenn es sie nicht gibt.
Result evaluate(const WaterSheet &sheet, const WaterSheet *previous,
                const QList<Apartment> &apartments, const QList<Tenancy> &tenancies);

} // namespace Water
