#pragma once

#include <QString>
#include <QStringList>

#include <optional>

class Database;

// Nummern und Reihenfolge von Häusern oder von den Wohnungen eines Hauses. Jede Nummer gibt es
// darin nur einmal. Sortiert ist nach Nummer oder so, wie es setOrder() festgelegt hat; die
// Tabelle hat dafür die Spalten number und position (NULL = nach Nummer).
class Numbering
{
public:
    // Ohne parentColumn zählt die ganze Tabelle.
    explicit Numbering(Database &database, const QString &table,
                       const QString &parentColumn = {}, const QString &parentId = {});

    // Für ORDER BY, alias ist der Name der Tabelle in der Abfrage.
    static QString orderBy(const QString &alias);

    // Die größte Nummer plus eins.
    std::optional<int> next();

    // Die Nummer, mit der gespeichert werden kann; 0 wird beim Anlegen (ohne ID) zur nächsten.
    // std::nullopt, wenn sie fehlt (missingText) oder vergeben ist. takenText enthält %1 für
    // die Nummer und %2 für den Namen, der sie schon hat.
    std::optional<int> claim(int number, const QString &id, const QString &missingText,
                             const QString &takenText);

    // Eigene Reihenfolge; die Nummern bleiben. Entspricht sie den Nummern oder ist ids leer,
    // gelten wieder die Nummern.
    bool setOrder(const QStringList &ids);

    // Vergibt die Nummern neu, von 1 an in der jetzigen Reihenfolge.
    bool renumber();

    QString errorString() const { return m_error; }

private:
    Database &m_database;
    QString m_table;
    QString m_condition;
    QString m_parentId;
    QString m_error;
};
