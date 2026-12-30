#pragma once

#include "Billing.h"
#include "ListModel.h"
#include "StatementRepository.h"
#include "WaterRepository.h"

#include <QVariantList>
#include <QVariantMap>

// Abrechnungen eines Hauses, eine je Jahr. Aufbau wie die Modelle in Models.h.
class StatementModel : public ListModel
{
    Q_OBJECT

public:
    explicit StatementModel(Database &database, QObject *parent = nullptr);

    // Mit withResults stehen in jeder Zeile die Kosten; das braucht nur die Liste der Jahre.
    Q_INVOKABLE bool load(const QString &houseId, bool withResults = false);

    // Liste von { id, text } für die Jahre, das neueste zuerst. Mit tenancyId nur die Jahre,
    // in denen der Mieter hier gewohnt hat.
    Q_INVOKABLE QVariantList years(const QString &tenancyId = {});

    // values enthält year, costs als Liste von { name, key, amount, isWater } und tenants
    // als { <ID aus tenants()>: { heating, water,
    // operatingPrepaid, heatingPrepaid } }, bei einem Leerstand nur heating. Beim Speichern
    // kann dort auch confirmed stehen, siehe tenants().
    Q_INVOKABLE QVariantMap values(const QString &id);
    // Vorschlag für eine neue Abrechnung: Posten und Schlüssel wie im letzten Jahr.
    Q_INVOKABLE QVariantMap defaults();
    // Wer in dem Jahr hier gewohnt hat, als Liste von { id, vacant, tenant, number, place, persons,
    // operatingPrepaid, heatingPrepaid, water }. Die Vorauszahlungen ergeben sich aus den
    // Monatsbeträgen, water aus den Wasserständen; leer, wenn es keine gibt. Dazwischen steht
    // jeder Leerstand mit vacant = true, apartmentId und afterTenancyId. beforeFirst heißt: vor
    // dem ersten Mieter; confirmed, ob die Wohnung da bestätigt leer stand.
    Q_INVOKABLE QVariantList tenants(const QString &year);
    // „LEERSTAND“ oder „KEIN MIETER EINGETRAGEN“, siehe Billing::vacantText.
    Q_INVOKABLE QString vacantText(bool confirmed) const { return Billing::vacantText(confirmed); }
    // Verteilungsschlüssel zur Auswahl, als Liste von { value, text }.
    Q_INVOKABLE QVariantList keys() const;
    // Vergleicht die einzelnen Heizkosten mit dem Gesamtbetrag, als { sum, rest }. Alles so,
    // wie es in den Feldern steht; Ungültiges zählt nicht.
    Q_INVOKABLE QVariantMap heatingCheck(const QString &total, const QStringList &amounts) const;

    Q_INVOKABLE QString save(const QVariantMap &values);
    Q_INVOKABLE QString removeText(const QString &id) const;
    Q_INVOKABLE bool remove(const QString &id);

private:
    StatementRepository m_repository;
    ApartmentRepository m_apartments;
    TenancyRepository m_tenancies;
    WaterRepository m_water;
    QString m_houseId;
    QList<Statement> m_statements;
};

// Ergebnis einer Abrechnung: eine Zeile je Mieter, dazu die Einzelheiten für jeden.
class BillingModel : public ListModel
{
    Q_OBJECT
    Q_PROPERTY(QString summary READ summary NOTIFY summaryChanged)

public:
    explicit BillingModel(Database &database, QObject *parent = nullptr);

    QString summary() const { return m_summary; }
    QString houseId() const { return m_houseId; }
    const Billing::Result &result() const { return m_result; }
    const Billing::Share *share(const QString &tenancyId) const; // nullptr, wenn es sie nicht gibt

    Q_INVOKABLE bool load(const QString &statementId);
    Q_INVOKABLE QString apartmentOf(const QString &tenancyId) const;
    // Leer, wenn der Mieter in dem Jahr nicht hier gewohnt hat, sonst { period, lines, sum,
    // complete, operatingPrepaid, heatingPrepaid, operatingNote, heatingNote, balanceTitle,
    // balance }.
    // complete heißt: Posten und Vorauszahlungen sind vollständig.
    // lines ist eine Liste von { name, basis, amount, total }.
    Q_INVOKABLE QVariantMap ofTenancy(const QString &tenancyId) const;

signals:
    void summaryChanged();

private:
    StatementRepository m_repository;
    ApartmentRepository m_apartments;
    TenancyRepository m_tenancies;
    WaterRepository m_water;
    QString m_houseId;
    Billing::Result m_result;
    QString m_summary;
};
