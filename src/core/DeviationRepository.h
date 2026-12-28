#pragma once

#include "Billing.h"

#include <QList>
#include <QString>

#include <optional>

class Database;

// Ein Mieter, dessen Vorauszahlungen in einer Abrechnung von Hand geändert wurden und nicht zu
// seinen Monatsbeträgen passen.
struct Deviation
{
    QString statementId;
    QString houseId;
    QString apartmentId;
    QString tenancyId;
    QString houseName;
    QString apartmentName;
    QString tenant;
    int year = 0;
    std::optional<qint64> operatingCents; // von Hand eingetragen, leer = wie vereinbart
    std::optional<qint64> heatingCents;
    Billing::Prepaid agreed;
    // Der Nutzer hat bestätigt, dass die Abweichung stimmt. Gilt nur für genau diese Beträge.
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
    Database &m_database;
    QString m_error;
};
