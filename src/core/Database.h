#pragma once

#include <QSqlDatabase>
#include <QString>

// Öffnet die SQLite-Datei und bringt ihr Schema auf den aktuellen Stand.
class Database
{
public:
    Database();
    ~Database();
    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    // Legt die Datei an, falls sie fehlt. Bei false steht der Grund in errorString().
    bool open(const QString &filePath);

    QSqlDatabase connection() const;
    QString errorString() const { return m_error; }

private:
    bool migrate();

    QString m_connectionName;
    QString m_error;
};
