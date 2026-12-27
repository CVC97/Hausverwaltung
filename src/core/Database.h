#pragma once

#include <QSqlDatabase>
#include <QString>

#include <functional>

// Öffnet die SQLite-Datei und bringt ihr Schema auf den aktuellen Stand.
class Database
{
public:
    Database();
    ~Database();
    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    // Legt die Datei an, falls sie fehlt. Bei false steht der Grund in errorString().
    // prepare läuft vor einer Umstellung des Schemas und erfährt, ob eine ansteht. Liefert es
    // false, wird nichts geändert und das Öffnen abgebrochen.
    bool open(const QString &filePath, const std::function<bool(bool)> &prepare = {});
    void close();
    bool isReady() const { return m_ready; } // geöffnet und auf aktuellem Stand

    static int latestVersion();

    QSqlDatabase connection() const;
    QString errorString() const { return m_error; }

private:
    bool migrate(const std::function<bool(bool)> &prepare);

    bool m_ready = false;
    QString m_connectionName;
    QString m_error;
};
