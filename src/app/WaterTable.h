#pragma once

#include "HouseRepository.h"
#include "Water.h"

#include <QDate>
#include <QStringList>

class QIODevice;

// Die Wasserstände eines Hauses als Tabelle zum Drucken, aufgebaut wie die bisherige Liste des
// Auftraggebers: je Mieter eine Zeile, je Zähler eine Gruppe von Spalten.
struct WaterTable
{
    House house;
    int year = 0;
    Water::Result result;
    QDate date; // Datum des Ausdrucks

    // Zähler mit eigenen Spalten, höchstens drei: die Bezeichnungen, die es in mindestens der
    // Hälfte der Zeilen gibt. Alle anderen stehen mit ihrer Bezeichnung in einer freien Zelle.
    QStringList groups() const;

    // Dateiname, der auf jedem System erlaubt ist.
    QString fileName() const;

    // Vergleich mit der Hauptwasseruhr, auch für die Oberfläche: „Wasser zugeordnet: 320 von
    // 350 m³“ und was davon fehlt oder zu viel ist.
    static QString assignedText(const Water::Result &result);
    static QString restText(const Water::Result &result);

    // Fehlende Stände bleiben leer, damit man sie von Hand eintragen kann.
    bool writePdf(QIODevice *device) const;
};
