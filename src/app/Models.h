#pragma once

#include "ApartmentRepository.h"
#include "HouseRepository.h"
#include "ListModel.h"
#include "TenancyRepository.h"

#include <QVariantMap>

// Alle drei Modelle sind für die Oberfläche gleich aufgebaut:
//   values(id)       Werte für Anzeige und Formular, in deutscher Schreibweise
//   save(values)     speichert; ohne "id" wird neu angelegt. Ergebnis: ID, leer bei einem Fehler
//   removeText(id)   erklärt vor dem Löschen, was verloren geht
//   remove(id)       löscht

class HouseModel : public ListModel
{
    Q_OBJECT
    // Kurzer Überblick über alle Häuser, leer solange es keins gibt.
    Q_PROPERTY(QString summary READ summary NOTIFY summaryChanged)

public:
    explicit HouseModel(Database &database, QObject *parent = nullptr);

    QString summary() const { return m_summary; }

    Q_INVOKABLE bool load();
    Q_INVOKABLE QVariantMap values(const QString &id) const;
    Q_INVOKABLE QString save(const QVariantMap &values);
    Q_INVOKABLE QString removeText(const QString &id) const;
    Q_INVOKABLE bool remove(const QString &id);

signals:
    void summaryChanged();

private:
    HouseRepository m_repository;
    ApartmentRepository m_apartments;
    QList<House> m_houses;
    QString m_summary;
};

class ApartmentModel : public ListModel
{
    Q_OBJECT

public:
    explicit ApartmentModel(Database &database, QObject *parent = nullptr);

    // values, removeText und remove gelten für jede Wohnung, auch aus einem anderen Haus.
    Q_INVOKABLE bool load(const QString &houseId);
    Q_INVOKABLE QVariantMap values(const QString &id);
    Q_INVOKABLE QString save(const QVariantMap &values);
    Q_INVOKABLE QString removeText(const QString &id);
    Q_INVOKABLE bool remove(const QString &id);

private:
    ApartmentRepository m_repository;
    QString m_houseId;
};

class TenancyModel : public ListModel
{
    Q_OBJECT

public:
    explicit TenancyModel(Database &database, QObject *parent = nullptr);

    Q_INVOKABLE bool load(const QString &apartmentId);
    Q_INVOKABLE QVariantMap values(const QString &id) const;
    Q_INVOKABLE QString save(const QVariantMap &values);
    Q_INVOKABLE QString removeText(const QString &id) const;
    Q_INVOKABLE bool remove(const QString &id);

private:
    TenancyRepository m_repository;
    QString m_apartmentId;
    QList<Tenancy> m_tenancies;
};
