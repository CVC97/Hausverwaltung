#pragma once

#include "Income.h"

#include <QObject>
#include <QVariantMap>

// Einnahmen eines Hauses. Es gibt nichts einzugeben, alles ergibt sich aus den Monatsbeträgen
// beim Mieter.
class IncomeModel : public QObject
{
    Q_OBJECT

public:
    explicit IncomeModel(Database &database, QObject *parent = nullptr);

    // month ist „JJJJ-MM“, leer = der laufende. Ergebnis: { month, previous, next, monthName,
    // year, summary, problems, lines, monthSum, yearSum, yearRent }. lines hat je Mieter
    // { apartmentId, tenancyId, title, number, subtitle, area, price, change, rent,
    // garage, ancillary, total }, price ist die Miete je m². Die Summen haben
    // { rent, garage, ancillary, total }.
    Q_INVOKABLE QVariantMap of(const QString &houseId, const QString &month);

    // Der Tag, für den month gilt.
    static QDate dayOf(const QString &month);

private:
    Database &m_database;
};
