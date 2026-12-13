#pragma once

#include <QDate>
#include <QList>
#include <QString>

#include <optional>

class Database;

struct Tenancy
{
    QString id; // UUID, wird beim Anlegen vergeben
    QString apartmentId;
    QString tenant;
    QDate start;
    std::optional<QDate> end; // letzter Miettag; leer, solange das Mietverhältnis läuft
};

class TenancyRepository
{
public:
    explicit TenancyRepository(Database &database) : m_database(database) {}

    // Das neueste Mietverhältnis zuerst.
    std::optional<QList<Tenancy>> ofApartment(const QString &apartmentId);

    // Ohne ID wird neu angelegt (und die ID vergeben), sonst geändert.
    // Lehnt Zeiträume ab, die sich mit einem anderen Mietverhältnis der Wohnung überschneiden.
    bool save(Tenancy &tenancy);

    bool remove(const QString &id);

    QString errorString() const { return m_error; }

private:
    bool checkOverlap(const Tenancy &tenancy);

    Database &m_database;
    QString m_error;
};
