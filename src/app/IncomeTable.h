#pragma once

#include "HouseRepository.h"
#include "Income.h"

class QIODevice;

// Die Einnahmen eines Hauses als Tabelle zum Drucken, mit den Spalten der bisherigen Liste des
// Auftraggebers.
struct IncomeTable
{
    House house;
    Income::Result result;
    QDate date; // Datum des Ausdrucks

    // Dateiname, der auf jedem System erlaubt ist.
    QString fileName() const;

    // Fehlende Beträge bleiben leer.
    bool writePdf(QIODevice *device) const;
};
