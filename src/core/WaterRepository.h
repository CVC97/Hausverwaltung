#pragma once

#include "Water.h"

class Database;

class WaterRepository
{
public:
    explicit WaterRepository(Database &database) : m_database(database) {}

    // Das neueste Jahr zuerst, ohne Zähler.
    std::optional<QList<WaterSheet>> ofHouse(const QString &houseId);

    // Vollständig; std::nullopt, wenn es die Liste nicht gibt oder bei einem Datenbankfehler.
    std::optional<WaterSheet> find(const QString &id);

    // Verbrauch je Mieter, zusammen mit den Ständen des Vorjahres. Die Liste muss dafür noch
    // nicht gespeichert sein.
    std::optional<Water::Result> evaluate(const WaterSheet &sheet);

    // Verbrauch je Mietverhältnis in Tausendstel-Kubikmetern, nur wo alle Stände da sind.
    // Leer, wenn es für das Jahr keine Wasserstände gibt; std::nullopt bei einem Fehler.
    std::optional<QHash<QString, qint64>> consumption(const QString &houseId, int year);

    // Ohne ID wird neu angelegt (und die ID vergeben), sonst geändert.
    // Pro Haus und Jahr gibt es höchstens eine Liste.
    bool save(WaterSheet &sheet);

    bool remove(const QString &id);

    QString errorString() const { return m_error; }

private:
    // Leere ID, wenn es für das Jahr keine Liste gibt.
    std::optional<QString> idOf(const QString &houseId, int year);
    bool check(const WaterSheet &sheet);
    bool write(const WaterSheet &sheet, const QString &id, bool isNew);

    Database &m_database;
    QString m_error;
};
