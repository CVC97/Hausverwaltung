#pragma once

#include "ApartmentRepository.h"
#include "HouseRepository.h"
#include "ListModel.h"
#include "TenancyRepository.h"

#include <QVariantMap>

// Liste, deren Zeilen eine Nummer haben und sich verschieben lassen.
class NumberedModel : public ListModel
{
    Q_OBJECT
    // Ob die Reihenfolge den Nummern entspricht, also nichts verschoben wurde.
    Q_PROPERTY(bool sortedByNumber READ sortedByNumber NOTIFY orderChanged)

public:
    using ListModel::ListModel;

    bool sortedByNumber() const { return m_sortedByNumber; }

    Q_INVOKABLE QString nextNumber(); // Vorschlag für einen neuen Eintrag
    // Speichert die Reihenfolge, die nach move() zu sehen ist.
    Q_INVOKABLE bool saveOrder();
    Q_INVOKABLE bool sortByNumber();
    Q_INVOKABLE bool renumber(); // von 1 an in der jetzigen Reihenfolge

signals:
    void orderChanged();

protected:
    void setNumberedRows(const QList<Row> &rows);

private:
    virtual Numbering numbering() = 0;
    virtual bool reload() = 0;
    void updateOrder();

    bool m_sortedByNumber = true;
};

// Alle drei Modelle sind für die Oberfläche gleich aufgebaut:
//   values(id)       Werte für Anzeige und Formular, in deutscher Schreibweise
//   save(values)     speichert; ohne "id" wird neu angelegt. Ergebnis: ID, leer bei einem Fehler
//   removeText(id)   erklärt vor dem Löschen, was verloren geht
//   remove(id)       löscht

class HouseModel : public NumberedModel
{
    Q_OBJECT
    // Kurzer Überblick über alle Häuser, leer solange es keins gibt.
    Q_PROPERTY(QString summary READ summary NOTIFY summaryChanged)
    // Siehe Income::yearly, für alle Häuser zusammen; in den Zeilen steht der Betrag je Haus.
    // Leer, solange es keine Wohnung gibt.
    Q_PROPERTY(QString yearlyIncome READ yearlyIncome NOTIFY summaryChanged)
    Q_PROPERTY(bool yearlyComplete READ yearlyComplete NOTIFY summaryChanged)

public:
    explicit HouseModel(Database &database, QObject *parent = nullptr);

    QString summary() const { return m_summary; }
    QString yearlyIncome() const { return m_yearlyIncome; }
    bool yearlyComplete() const { return m_yearlyComplete; }

    Q_INVOKABLE bool load();
    Q_INVOKABLE QVariantMap values(const QString &id) const;
    Q_INVOKABLE QString save(const QVariantMap &values);
    Q_INVOKABLE QString removeText(const QString &id) const;
    Q_INVOKABLE bool remove(const QString &id);

signals:
    void summaryChanged();

private:
    Numbering numbering() override { return m_repository.numbering(); }
    bool reload() override { return load(); }

    HouseRepository m_repository;
    ApartmentRepository m_apartments;
    TenancyRepository m_tenancies;
    QList<House> m_houses;
    QString m_summary;
    QString m_yearlyIncome;
    bool m_yearlyComplete = true;
};

class ApartmentModel : public NumberedModel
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
    Numbering numbering() override { return m_repository.numbering(m_houseId); }
    bool reload() override { return load(m_houseId); }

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
