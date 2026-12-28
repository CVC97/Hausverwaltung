#pragma once

#include "Billing.h"

#include <QList>
#include <QString>

#include <optional>

class Database;

// Ein von Hand eingetragener Wert, der nicht zu dem passt, woraus er sich sonst ergibt. Es gibt
// zwei Arten, je nachdem, welche ID gesetzt ist:
//   statementId  Vorauszahlungen oder Verbrauch eines Mieters in einer Abrechnung, ein Eintrag
//                für beides zusammen
//   sheetId      Anfangsstand eines Wasserzählers
struct Deviation
{
    QString statementId;
    QString sheetId;
    QString houseId;
    QString apartmentId;
    QString tenancyId;
    QString houseName;
    QString apartmentName;
    QString tenant;
    int year = 0;

    // Abrechnung: von Hand eingetragen, leer = wie vereinbart bzw. abgelesen.
    std::optional<qint64> operatingCents = {};
    std::optional<qint64> heatingCents = {};
    std::optional<qint64> waterMilli = {};
    std::optional<Billing::Prepaid> agreed = {};  // nur, wenn ein Betrag eingetragen ist
    std::optional<qint64> meteredMilli = {};      // nur, wenn ein Verbrauch eingetragen ist

    // Wasserstände
    QString meterId = {};
    QString meterName = {};
    qint64 startMilli = 0;
    qint64 previousMilli = 0; // zuletzt abgelesen

    // Der Nutzer hat bestätigt, dass die Abweichung stimmt. Gilt nur für genau diese Werte.
    bool cleared = false;
};

class DeviationRepository
{
public:
    explicit DeviationRepository(Database &database) : m_database(database) {}

    // Aus allen Häusern, das neueste Jahr zuerst.
    std::optional<QList<Deviation>> all();

    bool setCleared(const Deviation &deviation, bool cleared);

    QString errorString() const { return m_error; }

private:
    bool addStatements(QList<Deviation> &result);
    bool addReadings(QList<Deviation> &result);

    Database &m_database;
    QString m_error;
};
