#include "StatementModels.h"

#include "Format.h"

#include <algorithm>
#include <cstdlib>

using namespace Qt::StringLiterals;

namespace {

// Zusatz in der Auswahl, damit m² und m³ auf einen Blick zu unterscheiden sind.
QString unitText(CostKey key)
{
    return key == CostKey::Area ? u" (m²)"_s : key == CostKey::Water ? u" (m³)"_s : QString();
}

// „2 Personen“ oder „erst 2, dann 3 Personen“.
QString spansText(const QList<Billing::PersonSpan> &spans)
{
    if (spans.isEmpty())
        return u"Personenzahl fehlt"_s;
    if (spans.size() == 1 && spans.constFirst().persons == 1)
        return u"1 Person"_s;
    QStringList counts;
    for (const Billing::PersonSpan &span : spans)
        counts << QString::number(span.persons);
    return (spans.size() > 1 ? u"erst "_s : QString()) + counts.join(u", dann "_s) + u" Personen"_s;
}

QString moneyText(const std::optional<qint64> &cents)
{
    return cents ? Format::money(*cents) : QString();
}

QString balanceTitle(qint64 cents)
{
    return cents < 0 ? u"Guthaben"_s : u"Nachzahlung"_s;
}

constexpr CostKey allKeys[] = {CostKey::Area, CostKey::Unit, CostKey::Persons, CostKey::Water,
                               CostKey::Heating};

// Kennung eines Leerstands im Formular, neben denen der Mieter.
QString vacancyId(const VacancyKey &key)
{
    return u"leer:%1:%2"_s.arg(key.first, key.second);
}

QString euro(qint64 cents)
{
    return Format::money(cents) + u" €"_s;
}

QVariantMap costValues(const Cost &cost, bool withAmount)
{
    return {{u"name"_s, cost.name},
            {u"key"_s, static_cast<int>(cost.key)},
            {u"amount"_s, withAmount ? moneyText(cost.amountCents) : QString()},
            {u"isWater"_s, cost.isWater}};
}

// Posten der Beispielabrechnung des Auftraggebers, für die allererste Abrechnung eines Hauses.
QList<Cost> usualCosts()
{
    return {{u"Gartenarbeiten"_s, CostKey::Unit, {}},
            {u"Heizungskosten"_s, CostKey::Heating, {}},
            {u"Schornsteinfeger"_s, CostKey::Area, {}},
            {u"Rauchmelder Wartung"_s, CostKey::Area, {}},
            {u"Wasser"_s, CostKey::Water, {}, true},
            {u"Kanal-Gebühren"_s, CostKey::Persons, {}},
            {u"Allgemeinstrom"_s, CostKey::Persons, {}},
            {u"Müllbeseitigung"_s, CostKey::Persons, {}},
            {u"Grundsteuer"_s, CostKey::Area, {}},
            {u"Versicherung Brand"_s, CostKey::Area, {}}};
}

// Erklärt, wie der Anteil zustande kommt, z. B. „60,00 von 640,00 m², 90 von 365 Tagen“.
QString basisText(const Billing::Line &line, const Billing::Share &share, int allDays)
{
    const QString daysText = u", %1 von %2 Tagen"_s.arg(share.days).arg(allDays);
    switch (line.cost.key) {
    case CostKey::Unit:
        return u"%1 von %2 Wohnungen"_s.arg(line.share).arg(line.total) + daysText;
    case CostKey::Area:
        return u"%1 von %2 m²"_s.arg(Format::area(static_cast<int>(line.share)),
                                     Format::area(static_cast<int>(line.total)))
            + daysText;
    case CostKey::Persons: {
        // Rechenweg dazu, z. B. „930 von 4.015 (2 × 165 + 3 × 200)“.
        QStringList spans;
        for (const Billing::PersonSpan &span : share.spans)
            spans << u"%1 × %2"_s.arg(span.persons).arg(span.days);
        return u"%1 von %2 (%3)"_s.arg(Format::number(line.share), Format::number(line.total),
                                       spans.join(u" + "_s));
    }
    case CostKey::Water:
        return u"%1 von %2 m³"_s.arg(Format::volume(line.share), Format::volume(line.total))
            + (share.meteredMilli && *share.meteredMilli != line.share
                   ? u", von Hand eingetragen, abgelesen sind %1 m³"_s
                         .arg(Format::volume(*share.meteredMilli))
                   : QString());
    case CostKey::Heating:
        return u"fertiger Betrag"_s;
    }
    Q_UNREACHABLE_RETURN({});
}

// Rechnet eine gespeicherte Abrechnung aus. std::nullopt bei einem Fehler, der dann in error steht.
std::optional<Billing::Result> calculate(StatementRepository &statements,
                                         ApartmentRepository &apartmentRepository,
                                         TenancyRepository &tenancyRepository,
                                         WaterRepository &water, const QString &id, QString &error,
                                         QString *houseId = nullptr)
{
    const auto statement = statements.find(id);
    if (!statement) {
        error = statements.errorString();
        return std::nullopt;
    }
    const auto apartments = apartmentRepository.ofHouse(statement->houseId, QDate::currentDate());
    if (!apartments) {
        error = apartmentRepository.errorString();
        return std::nullopt;
    }
    const auto tenancies = tenancyRepository.ofHouse(statement->houseId);
    if (!tenancies) {
        error = tenancyRepository.errorString();
        return std::nullopt;
    }
    const auto metered = water.consumption(statement->houseId, statement->year);
    if (!metered) {
        error = water.errorString();
        return std::nullopt;
    }
    if (houseId)
        *houseId = statement->houseId;
    return Billing::calculate(*statement, *apartments, *tenancies, *metered);
}

} // namespace

// --- Abrechnungen eines Hauses ---

StatementModel::StatementModel(Database &database, QObject *parent)
    : ListModel(parent)
    , m_repository(database)
    , m_apartments(database)
    , m_tenancies(database)
    , m_water(database)
{
}

bool StatementModel::load(const QString &houseId, bool withResults)
{
    const auto statements = m_repository.ofHouse(houseId);
    if (!statements) {
        setError(m_repository.errorString());
        return false;
    }
    m_houseId = houseId;
    m_statements = *statements;
    QList<Row> rows;
    QString error;
    for (const Statement &statement : std::as_const(m_statements)) {
        Row row{statement.id, QString::number(statement.year), {}, {}};
        if (withResults) {
            const auto result = calculate(m_repository, m_apartments, m_tenancies, m_water,
                                          statement.id, error);
            if (result) {
                row.subtitle = u"Kosten %1"_s.arg(euro(result->totalCents));
                row.detail = result->problems.isEmpty() ? u"vollständig"_s : u"unvollständig"_s;
            }
        }
        rows.append(row);
    }
    setRows(rows);
    setError(error);
    return true;
}

QVariantList StatementModel::years(const QString &tenancyId)
{
    std::optional<Tenancy> tenancy;
    if (!tenancyId.isEmpty()) {
        const auto tenancies = m_tenancies.ofHouse(m_houseId);
        if (!tenancies)
            return {};
        const auto it = std::find_if(tenancies->begin(), tenancies->end(),
                                     [&](const Tenancy &t) { return t.id == tenancyId; });
        if (it == tenancies->end())
            return {};
        tenancy = *it;
    }
    QVariantList result;
    for (const Statement &statement : std::as_const(m_statements)) {
        if (!tenancy || Billing::inYear(*tenancy, statement.year))
            result.append(QVariantMap{{u"id"_s, statement.id},
                                      {u"text"_s, QString::number(statement.year)}});
    }
    return result;
}

QVariantMap StatementModel::values(const QString &id)
{
    const auto statement = m_repository.find(id);
    if (!statement)
        return {};
    QVariantList costs;
    for (const Cost &cost : statement->costs)
        costs.append(costValues(cost, true));
    QVariantMap tenants;
    for (auto it = statement->tenants.begin(); it != statement->tenants.end(); ++it) {
        tenants.insert(it.key(), QVariantMap{
            {u"heating"_s, moneyText(it->heatingCents)},
            {u"operatingPrepaid"_s, moneyText(it->operatingPrepaidCents)},
            {u"heatingPrepaid"_s, moneyText(it->heatingPrepaidCents)},
            {u"water"_s, it->waterMilli ? Format::volume(*it->waterMilli) : QString()}});
    }
    for (auto it = statement->vacancies.begin(); it != statement->vacancies.end(); ++it)
        tenants.insert(vacancyId(it.key()), QVariantMap{{u"heating"_s, Format::money(it.value())}});
    return {{u"id"_s, statement->id},
            {u"year"_s, QString::number(statement->year)},
            {u"costs"_s, costs},
            {u"tenants"_s, tenants}};
}

QVariantMap StatementModel::defaults()
{
    int year = QDate::currentDate().year() - 1; // abgerechnet wird das vergangene Jahr
    QList<Cost> costs = usualCosts();
    if (!m_statements.isEmpty()) {
        if (const auto last = m_repository.find(m_statements.constFirst().id)) {
            year = last->year + 1;
            costs = last->costs;
        }
    }
    QVariantList costList;
    for (const Cost &cost : std::as_const(costs))
        costList.append(costValues(cost, false));
    return {{u"year"_s, QString::number(year)}, {u"costs"_s, costList}};
}

QVariantList StatementModel::tenants(const QString &year)
{
    bool ok = false;
    const int number = year.trimmed().toInt(&ok);
    if (!ok || number < 1900 || number > 9999)
        return {};
    const auto apartments = m_apartments.ofHouse(m_houseId, QDate::currentDate());
    const auto tenancies = m_tenancies.ofHouse(m_houseId);
    const auto metered = m_water.consumption(m_houseId, number);
    if (!apartments || !tenancies || !metered)
        return {};
    // Dieselbe Auswahl und Reihenfolge wie in der fertigen Abrechnung.
    Statement empty;
    empty.year = number;
    const Billing::Result result = Billing::calculate(empty, *apartments, *tenancies, *metered);
    QVariantList list;
    qsizetype nextVacancy = 0;
    const auto addVacancies = [&](qsizetype position) {
        for (; nextVacancy < result.vacancies.size()
               && result.vacancies.at(nextVacancy).position == position; ++nextVacancy) {
            const Billing::VacantShare &vacant = result.vacancies.at(nextVacancy);
            list.append(QVariantMap{{u"id"_s, vacancyId(vacant.key())},
                                    {u"vacant"_s, true},
                                    {u"apartmentId"_s, vacant.apartmentId},
                                    {u"afterTenancyId"_s, vacant.vacancy.afterTenancyId},
                                    {u"beforeFirst"_s, vacant.beforeFirst},
                                    {u"confirmed"_s, vacant.confirmed},
                                    {u"from"_s, vacant.vacancy.from},
                                    {u"tenant"_s, Billing::vacantText(vacant.confirmed)},
                                    {u"number"_s, QString::number(vacant.apartmentNumber)},
                                    {u"place"_s, u"%1, %2 bis %3"_s.arg(
                                         vacant.apartmentName, Format::date(vacant.vacancy.from),
                                         Format::date(*vacant.vacancy.to))},
                                    {u"persons"_s, QString()},
                                    {u"operatingPrepaid"_s, QString()},
                                    {u"heatingPrepaid"_s, QString()},
                                    {u"water"_s, QString()}});
        }
    };
    for (qsizetype i = 0; i < result.shares.size(); ++i) {
        addVacancies(i);
        const Billing::Share &share = result.shares.at(i);
        QString place = share.apartmentName;
        if (share.days < result.days)
            place += u", %1 bis %2"_s.arg(Format::date(share.from), Format::date(share.to));
        list.append(QVariantMap{{u"id"_s, share.tenancy.id},
                                {u"vacant"_s, false},
                                {u"tenant"_s, share.tenancy.tenant},
                                {u"number"_s, QString::number(share.apartmentNumber)},
                                {u"place"_s, place},
                                {u"persons"_s, spansText(share.spans)},
                                {u"operatingPrepaid"_s, moneyText(share.operatingPrepaidCents)},
                                {u"heatingPrepaid"_s, moneyText(share.heatingPrepaidCents)},
                                {u"water"_s, share.meteredMilli
                                                 ? Format::volume(*share.meteredMilli)
                                                 : QString()}});
    }
    addVacancies(result.shares.size());
    return list;
}

QVariantList StatementModel::keys() const
{
    QVariantList result;
    for (const CostKey key : allKeys)
        result.append(QVariantMap{{u"value"_s, static_cast<int>(key)},
                                  {u"text"_s, Billing::keyText(key) + unitText(key)}});
    return result;
}

QVariantMap StatementModel::heatingCheck(const QString &total, const QStringList &amounts) const
{
    qint64 sum = 0;
    for (const QString &amount : amounts)
        sum += Format::parseMoney(amount).value_or(0);
    const auto all = Format::parseMoney(total);
    if (!all)
        return {{u"sum"_s, u"Heizkosten zugeordnet: %1"_s.arg(euro(sum))},
                {u"rest"_s, u"Gesamtbetrag fehlt noch"_s}};
    const qint64 rest = *all - sum;
    return {{u"sum"_s, u"Heizkosten zugeordnet: %1 von %2"_s.arg(euro(sum), euro(*all))},
            {u"rest"_s, rest > 0 ? u"Noch %1"_s.arg(euro(rest))
                        : rest < 0 ? u"%1 zu viel"_s.arg(euro(-rest))
                                   : u"Alles zugeordnet"_s}};
}

QString StatementModel::save(const QVariantMap &values)
{
    const auto fail = [this](const QString &message) {
        setError(message);
        return QString();
    };

    Statement statement;
    statement.id = values.value(u"id"_s).toString();
    statement.houseId = m_houseId;
    statement.year = values.value(u"year"_s).toString().trimmed().toInt();

    const QVariantList costs = values.value(u"costs"_s).toList();
    for (const QVariant &entry : costs) {
        const QVariantMap map = entry.toMap();
        Cost cost;
        cost.name = map.value(u"name"_s).toString().trimmed();
        cost.key = static_cast<CostKey>(map.value(u"key"_s).toInt());
        cost.isWater = map.value(u"isWater"_s).toBool();
        const QString amount = map.value(u"amount"_s).toString().trimmed();
        if (cost.name.isEmpty() && amount.isEmpty())
            continue; // leere Zeile
        if (!amount.isEmpty()) {
            cost.amountCents = Format::parseMoney(amount);
            if (!cost.amountCents)
                return fail(u"Der Betrag für „%1“ ist ungültig. Beispiel: 1.234,56"_s
                                .arg(cost.name));
        }
        statement.costs.append(cost);
    }

    QHash<QString, QDate> vacantSince; // was sich an den Bestätigungen ändert
    const QVariantMap entries = values.value(u"tenants"_s).toMap();
    const QVariantList tenants = this->tenants(QString::number(statement.year));
    for (const QVariant &item : tenants) {
        const QVariantMap tenant = item.toMap();
        const QString id = tenant.value(u"id"_s).toString();
        const QString name = tenant.value(u"tenant"_s).toString();
        const QVariantMap entry = entries.value(id).toMap();
        const QString heating = entry.value(u"heating"_s).toString().trimmed();
        const QString consumption = entry.value(u"water"_s).toString().trimmed();
        TenantValues result;
        if (!heating.isEmpty()) {
            result.heatingCents = Format::parseMoney(heating);
            if (!result.heatingCents)
                return fail(u"Die Heizkosten von „%1“ sind ungültig. Beispiel: 273,50"_s
                                .arg(name));
        }
        if (tenant.value(u"vacant"_s).toBool()) {
            const bool before = tenant.value(u"confirmed"_s).toBool();
            const bool confirmed = entry.value(u"confirmed"_s, before).toBool();
            if (confirmed != before)
                vacantSince.insert(tenant.value(u"apartmentId"_s).toString(),
                                   confirmed ? tenant.value(u"from"_s).toDate() : QDate());
            if (result.heatingCents)
                statement.vacancies.insert({tenant.value(u"apartmentId"_s).toString(),
                                            tenant.value(u"afterTenancyId"_s).toString()},
                                           *result.heatingCents);
            continue;
        }
        if (!consumption.isEmpty()) {
            result.waterMilli = Format::parseVolume(consumption);
            if (!result.waterMilli)
                return fail(u"Der Wasserverbrauch von „%1“ ist ungültig. Beispiel: 8,5"_s
                                .arg(name));
        }
        const QString operatingPrepaid = entry.value(u"operatingPrepaid"_s).toString().trimmed();
        const QString heatingPrepaid = entry.value(u"heatingPrepaid"_s).toString().trimmed();
        result.operatingPrepaidCents = Format::parseMoney(operatingPrepaid);
        result.heatingPrepaidCents = Format::parseMoney(heatingPrepaid);
        if ((!operatingPrepaid.isEmpty() && !result.operatingPrepaidCents)
            || (!heatingPrepaid.isEmpty() && !result.heatingPrepaidCents))
            return fail(u"Eine Vorauszahlung von „%1“ ist ungültig. Beispiel: 960,00"_s.arg(name));
        // Nur Abweichungen speichern: So wirkt eine spätere Korrektur der Monatsbeträge oder
        // Wasserstände auch hier.
        const auto forget = [&tenant](std::optional<qint64> &cents, const QString &key) {
            if (cents && moneyText(cents) == tenant.value(key).toString())
                cents.reset();
        };
        forget(result.operatingPrepaidCents, u"operatingPrepaid"_s);
        forget(result.heatingPrepaidCents, u"heatingPrepaid"_s);
        if (result.waterMilli
            && Format::volume(*result.waterMilli) == tenant.value(u"water"_s).toString())
            result.waterMilli.reset();
        if (result.heatingCents || result.waterMilli || result.operatingPrepaidCents
            || result.heatingPrepaidCents)
            statement.tenants.insert(id, result);
    }

    if (!m_repository.save(statement, vacantSince))
        return fail(m_repository.errorString());
    load(m_houseId);
    return statement.id;
}

QString StatementModel::removeText(const QString &id) const
{
    for (const Statement &statement : m_statements) {
        if (statement.id == id)
            return u"Die Abrechnung %1 wird für alle Mieter des Hauses endgültig gelöscht, "
                   u"zusammen mit allen eingetragenen Kosten und Angaben."_s
                .arg(statement.year);
    }
    return {};
}

bool StatementModel::remove(const QString &id)
{
    if (!m_repository.remove(id)) {
        setError(m_repository.errorString());
        return false;
    }
    return load(m_houseId);
}

// --- Ergebnis ---

BillingModel::BillingModel(Database &database, QObject *parent)
    : ListModel(parent)
    , m_repository(database)
    , m_apartments(database)
    , m_tenancies(database)
    , m_water(database)
{
}

bool BillingModel::load(const QString &statementId)
{
    const auto fail = [this](const QString &message) {
        m_result = {};
        m_summary.clear();
        emit summaryChanged();
        setRows({});
        setError(message);
        return false;
    };
    QString error;
    const auto result = calculate(m_repository, m_apartments, m_tenancies, m_water, statementId,
                                  error, &m_houseId);
    if (!result)
        return fail(error);
    m_result = *result;
    QList<Row> rows;
    for (const Billing::Share &share : std::as_const(m_result.shares)) {
        const auto balance = share.balanceCents();
        rows.append({share.tenancy.id, share.tenancy.tenant,
                     u"%1, %2 bis %3"_s.arg(share.apartmentName, Format::date(share.from),
                                            Format::date(share.to)),
                     balance ? balanceTitle(*balance) + u" "_s + euro(std::abs(*balance))
                             : u"unvollständig"_s,
                     QString::number(share.apartmentNumber)});
    }
    setRows(rows);

    m_summary = u"Kosten %1"_s.arg(euro(m_result.totalCents));
    if (m_result.problems.isEmpty())
        m_summary += u"  ·  davon Mieter %1"_s.arg(euro(m_result.distributedCents));
    emit summaryChanged();
    setError(m_result.problems.isEmpty()
                 ? QString()
                 : u"Bitte ergänzen oder prüfen:\n"_s + m_result.problems.join(u'\n'));
    return true;
}

QString BillingModel::apartmentOf(const QString &tenancyId) const
{
    const Billing::Share *found = share(tenancyId);
    return found ? found->tenancy.apartmentId : QString();
}

const Billing::Share *BillingModel::share(const QString &tenancyId) const
{
    const auto it = std::find_if(m_result.shares.begin(), m_result.shares.end(),
                                 [&](const Billing::Share &s) { return s.tenancy.id == tenancyId; });
    return it == m_result.shares.end() ? nullptr : &*it;
}

QVariantMap BillingModel::ofTenancy(const QString &tenancyId) const
{
    const Billing::Share *share = this->share(tenancyId);
    if (!share)
        return {};
    QVariantList lines;
    for (const Billing::Line &line : share->lines) {
        const bool ok = line.missing.isEmpty();
        lines.append(QVariantMap{
            {u"name"_s, line.cost.name},
            {u"basis"_s, Billing::keyText(line.cost.key) + u": "_s
                             + (ok ? basisText(line, *share, m_result.days) : line.missing)},
            {u"amount"_s, ok ? euro(line.amountCents) : u"fehlt"_s},
            {u"total"_s, line.cost.amountCents ? u"von "_s + euro(*line.cost.amountCents)
                                               : QString()}});
    }
    const auto balance = share->balanceCents();
    const auto prepaidText = [](const std::optional<qint64> &cents) {
        return !cents ? u"fehlt"_s : *cents == 0 ? euro(0) : u"− "_s + euro(*cents);
    };
    // Woher die Vorauszahlung stammt; leer, wenn es beim Mieter keine Monatsbeträge gibt.
    const auto prepaidNote = [share](const std::optional<qint64> &cents, qint64 Billing::Prepaid::*part) {
        if (!share->agreed)
            return QString();
        const qint64 agreed = *share->agreed.*part;
        return cents == agreed ? u"Nach den vereinbarten Monatsbeträgen"_s
                               : u"Von Hand eingetragen, vereinbart sind %1"_s.arg(euro(agreed));
    };
    return {{u"period"_s, u"%1 bis %2 (%3 von %4 Tagen)"_s
                              .arg(Format::date(share->from), Format::date(share->to))
                              .arg(share->days)
                              .arg(m_result.days)},
            {u"lines"_s, lines},
            {u"sum"_s, euro(share->sumCents)},
            {u"operatingPrepaid"_s, prepaidText(share->operatingPrepaidCents)},
            {u"heatingPrepaid"_s, prepaidText(share->heatingPrepaidCents)},
            {u"operatingNote"_s, prepaidNote(share->operatingPrepaidCents,
                                             &Billing::Prepaid::operatingCents)},
            {u"heatingNote"_s, prepaidNote(share->heatingPrepaidCents,
                                           &Billing::Prepaid::heatingCents)},
            {u"balanceTitle"_s, balance ? balanceTitle(*balance) : QString()},
            {u"balance"_s, balance ? euro(std::abs(*balance)) : QString()},
            {u"complete"_s, balance.has_value()}};
}
