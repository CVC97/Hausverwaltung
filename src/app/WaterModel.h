#pragma once

#include "ListModel.h"
#include "WaterRepository.h"

#include <QVariantList>
#include <QVariantMap>

// Wasserstände eines Hauses, eine Liste je Jahr. Aufbau wie StatementModel.
class WaterModel : public ListModel
{
    Q_OBJECT

public:
    explicit WaterModel(Database &database, QObject *parent = nullptr);

    // Mit withResults steht in jeder Zeile der Verbrauch; das braucht nur die Liste der Jahre.
    Q_INVOKABLE bool load(const QString &houseId, bool withResults = false);

    // Liste von { id, text } für die Jahre, das neueste zuerst.
    Q_INVOKABLE QVariantList years() const;

    // Zur Anzeige: { summary, problems, shares }. shares hat je Mieter { apartment, tenant,
    // startLabel, endLabel, sum, lines }, lines je Zähler { name, number, start, end,
    // consumption }.
    Q_INVOKABLE QVariantMap sheet(const QString &id);

    // Für das Formular: year und meters als Liste von { id, apartmentId, name, number,
    // readings }. readings ist { <ID des Mieters>: { start, end } }.
    Q_INVOKABLE QVariantMap values(const QString &id);
    // Vorschlag für neue Wasserstände: dieselben Zähler wie im letzten Jahr.
    Q_INVOKABLE QVariantMap defaults();
    // Alle Wohnungen des Hauses als Liste von { id, name }.
    Q_INVOKABLE QVariantList apartments();
    // Wer in dem Jahr hier gewohnt hat, als Liste von { id, apartmentId, text, startLabel,
    // endLabel }, nach Einzug.
    Q_INVOKABLE QVariantList tenants(const QString &year);
    // Was bei einer Wohnung ohne Mieter steht, als { <Wohnung>: Text }, siehe Billing::vacantText.
    Q_INVOKABLE QVariantMap vacantTexts(const QString &year);
    // Letzter Stand des Vorjahres als { <ID des Zählers>: Stand }. id ist die Liste, die
    // gerade bearbeitet wird.
    Q_INVOKABLE QVariantMap previous(const QString &id, const QString &year);
    Q_INVOKABLE QString newMeterId() const;
    // { text, tooLow }; text ist leer, solange ein Stand fehlt.
    Q_INVOKABLE QVariantMap consumption(const QString &start, const QString &end) const;

    Q_INVOKABLE QString save(const QVariantMap &values);
    Q_INVOKABLE QString removeText(const QString &id) const;
    Q_INVOKABLE bool remove(const QString &id);

private:
    WaterRepository m_repository;
    ApartmentRepository m_apartments;
    TenancyRepository m_tenancies;
    QString m_houseId;
    QList<WaterSheet> m_sheets;
};
