#pragma once

#include "Statement.h"

#include <QDate>

class Database;

class StatementRepository
{
public:
    explicit StatementRepository(Database &database) : m_database(database) {}

    // Das neueste Jahr zuerst, ohne Kosten und Angaben zu den Mietern.
    std::optional<QList<Statement>> ofHouse(const QString &houseId);

    // Vollständig; std::nullopt, wenn es die Abrechnung nicht gibt oder bei einem Datenbankfehler.
    std::optional<Statement> find(const QString &id);

    // Ohne ID wird neu angelegt (und die ID vergeben), sonst geändert.
    // Pro Haus und Jahr gibt es höchstens eine Abrechnung.
    // vacantSince ändert für die genannten Wohnungen Apartment::vacantSince, im selben Schritt.
    bool save(Statement &statement, const QHash<QString, QDate> &vacantSince = {});

    bool remove(const QString &id);

    QString errorString() const { return m_error; }

private:
    bool check(const Statement &statement);
    bool write(const Statement &statement, const QString &id, bool isNew);
    bool writeVacantSince(const QHash<QString, QDate> &vacantSince);

    Database &m_database;
    QString m_error;
};
