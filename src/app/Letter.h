#pragma once

#include "Billing.h"
#include "HouseRepository.h"
#include "LandlordRepository.h"

class QIODevice;

// Der Brief mit der Abrechnung für einen Mieter, nach dem Vorbild der bisherigen Abrechnungen.
struct Letter
{
    Landlord landlord;
    House house;
    Billing::Result result;
    Billing::Share share;
    QDate date; // Datum des Briefs

    // Was für einen vollständigen Brief noch fehlt, sonst leer.
    QString problem() const;

    // „Sehr geehrter Herr Muster,“
    QString greeting() const;

    // Dateiname, der auf jedem System erlaubt ist.
    QString fileName() const;

    bool writePdf(QIODevice *device) const;
};
