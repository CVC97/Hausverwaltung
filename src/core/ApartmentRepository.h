#pragma once

#include "Numbering.h"

#include <QDate>
#include <QList>
#include <QString>

#include <optional>

class Database;

struct Apartment
{
    QString id; // UUID, wird beim Anlegen vergeben
    QString houseId;
    QString name;
    std::optional<int> areaCenti; // Wohnfläche in Hundertstel-Quadratmetern
    int number = 0; // eindeutig im Haus; 0 beim Anlegen = die nächste freie

    // Nur beim Lesen gefüllt.
    int tenancyCount = 0;
    QString currentTenant = {}; // leer, wenn am Stichtag nicht vermietet
    QDate currentSince = {};
    // Ab hier stand die Wohnung bis zu ihrem ersten Mieter bestätigt leer. Ungültig, solange das
    // niemand bestätigt hat; geändert wird es mit der Abrechnung, siehe StatementRepository.
    QDate vacantSince = {};

    // „3 · EG links“ für Meldungen. Der Name allein kann im Haus mehrmals vorkommen.
    QString label() const { return label(number, name); }
    static QString label(int number, const QString &name);
};

class ApartmentRepository
{
public:
    explicit ApartmentRepository(Database &database) : m_database(database) {}

    // Nach Nummer sortiert oder so, wie es numbering() festgelegt hat. Alle Listen mit Wohnungen
    // oder Mietern folgen dieser Reihenfolge. Der aktuelle Mieter bezieht sich auf den Stichtag.
    std::optional<QList<Apartment>> ofHouse(const QString &houseId, const QDate &today);

    // std::nullopt, wenn es die Wohnung nicht gibt oder die Datenbank einen Fehler meldet.
    std::optional<Apartment> find(const QString &id, const QDate &today);

    // Anzahl der Wohnungen in allen Häusern, die am Stichtag nicht vermietet sind.
    std::optional<int> vacantCount(const QDate &today);

    // Ohne ID wird neu angelegt (und die ID vergeben), sonst geändert.
    bool save(Apartment &apartment);

    // Nummern und Reihenfolge der Wohnungen eines Hauses.
    Numbering numbering(const QString &houseId);

    // Löscht auch alle Mietverhältnisse der Wohnung.
    bool remove(const QString &id);

    QString errorString() const { return m_error; }

private:
    // column ist die Spalte, die value entsprechen muss.
    std::optional<QList<Apartment>> select(const QString &column, const QString &value,
                                           const QDate &today);

    Database &m_database;
    QString m_error;
};
