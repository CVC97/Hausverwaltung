#include "Models.h"

#include "Billing.h"
#include "Format.h"
#include "Income.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

template<typename T>
const T *findById(const QList<T> &items, const QString &id)
{
    const auto it = std::find_if(items.begin(), items.end(),
                                 [&id](const T &item) { return item.id == id; });
    return it == items.end() ? nullptr : &*it;
}

QString address(const House &house)
{
    const QString town = u"%1 %2"_s.arg(house.postalCode, house.city).trimmed();
    QStringList parts{house.street, town};
    parts.removeAll(QString());
    return parts.join(u", "_s);
}

QString apartmentCountText(int count)
{
    return count == 1 ? u"1 Wohnung"_s : u"%1 Wohnungen"_s.arg(count);
}

QString period(const Tenancy &tenancy)
{
    const QString start = Format::date(tenancy.start);
    return tenancy.end ? u"%1 bis %2"_s.arg(start, Format::date(*tenancy.end))
                       : u"seit %1"_s.arg(start);
}

QString personsText(int persons)
{
    return persons == 1 ? u"1 Person"_s : u"%1 Personen"_s.arg(persons);
}

// Personenzahl heute, vor dem Einzug und nach dem Auszug die nächstliegende.
std::optional<int> currentPersons(const Tenancy &tenancy)
{
    std::optional<int> persons = tenancy.persons;
    for (const PersonChange &change : tenancy.changes) {
        if (change.from <= QDate::currentDate())
            persons = change.persons;
    }
    return persons;
}

QString moneyText(const std::optional<qint64> &cents)
{
    return cents ? Format::money(*cents) : QString();
}

// Was der Mieter zurzeit im Monat zahlt, vor dem Einzug und nach dem Auszug das nächstliegende.
QString paymentText(const Tenancy &tenancy)
{
    const QDate today = QDate::currentDate();
    const Payment *payment = tenancy.paymentAt(
        std::max(tenancy.start, std::min(tenancy.end.value_or(today), today)));
    return payment && payment->totalCents() > 0
        ? Format::money(payment->totalCents()) + u" € im Monat"_s : QString();
}

std::optional<int> parsePersons(const QString &text)
{
    bool ok = false;
    const int persons = text.toInt(&ok);
    return ok && persons >= 0 && persons <= 99 ? std::optional(persons) : std::nullopt;
}

QString incomeText(const Income::Yearly &income)
{
    return Format::shortMoney(income.cents) + u" €"_s;
}

} // namespace

// --- Nummern und Reihenfolge ---

QString NumberedModel::nextNumber()
{
    const auto number = numbering().next();
    return number ? QString::number(*number) : QString();
}

bool NumberedModel::saveOrder()
{
    QStringList ids;
    for (const Row &row : rows())
        ids.append(row.id);
    Numbering numbers = numbering();
    if (!numbers.setOrder(ids)) {
        reload(); // zeigt wieder, was gespeichert ist
        setError(numbers.errorString());
        return false;
    }
    setError({});
    updateOrder();
    return true;
}

bool NumberedModel::sortByNumber()
{
    Numbering numbers = numbering();
    if (!numbers.setOrder({})) {
        setError(numbers.errorString());
        return false;
    }
    return reload();
}

bool NumberedModel::renumber()
{
    Numbering numbers = numbering();
    if (!numbers.renumber()) {
        setError(numbers.errorString());
        return false;
    }
    return reload();
}

void NumberedModel::setNumberedRows(const QList<Row> &rows)
{
    setRows(rows);
    updateOrder();
}

void NumberedModel::updateOrder()
{
    const bool sorted = std::is_sorted(rows().begin(), rows().end(),
                                       [](const Row &a, const Row &b) {
                                           return a.number.toInt() < b.number.toInt();
                                       });
    if (sorted == m_sortedByNumber)
        return;
    m_sortedByNumber = sorted;
    emit orderChanged();
}

// --- Häuser ---

HouseModel::HouseModel(Database &database, QObject *parent)
    : NumberedModel(parent)
    , m_repository(database)
    , m_apartments(database)
    , m_tenancies(database)
{
}

bool HouseModel::load()
{
    const auto houses = m_repository.all();
    if (!houses) {
        setError(m_repository.errorString());
        return false;
    }
    const QDate today = QDate::currentDate();
    const auto vacant = m_apartments.vacantCount(today);
    if (!vacant) {
        setError(m_apartments.errorString());
        return false;
    }
    m_houses = *houses;
    QList<Row> rows;
    int apartmentCount = 0;
    Income::Yearly income;
    for (const House &house : std::as_const(m_houses)) {
        const auto tenancies = m_tenancies.ofHouse(house.id);
        if (!tenancies) {
            setError(m_tenancies.errorString());
            return false;
        }
        const Income::Yearly here = Income::yearly(today, *tenancies);
        income.cents += here.cents;
        income.complete = income.complete && here.complete;
        Row row{house.id, house.name, address(house), apartmentCountText(house.apartmentCount),
                QString::number(house.number)};
        if (house.apartmentCount > 0)
            row.amount = incomeText(here);
        if (!here.complete)
            row.detail += u"  ·  unvollständig"_s;
        rows.append(row);
        apartmentCount += house.apartmentCount;
    }
    setNumberedRows(rows);

    QStringList summary;
    if (!m_houses.isEmpty())
        summary << (count() == 1 ? u"1 Haus"_s : u"%1 Häuser"_s.arg(count()))
                << apartmentCountText(apartmentCount)
                       + (*vacant > 0 ? u" (%1 unvermietet)"_s.arg(*vacant) : QString());
    m_summary = summary.join(u"  ·  "_s);
    m_yearlyIncome = apartmentCount > 0 ? incomeText(income) : QString();
    m_yearlyComplete = income.complete;
    emit summaryChanged();
    setError({});
    return true;
}

QVariantMap HouseModel::values(const QString &id) const
{
    const House *house = findById(m_houses, id);
    if (!house)
        return {};
    return {{u"id"_s, house->id},
            {u"number"_s, QString::number(house->number)},
            {u"name"_s, house->name},
            {u"street"_s, house->street},
            {u"postalCode"_s, house->postalCode},
            {u"city"_s, house->city},
            {u"address"_s, address(*house)}};
}

QString HouseModel::save(const QVariantMap &values)
{
    House house;
    house.id = values.value(u"id"_s).toString();
    house.name = values.value(u"name"_s).toString();
    house.number = values.value(u"number"_s).toInt();
    house.street = values.value(u"street"_s).toString();
    house.postalCode = values.value(u"postalCode"_s).toString();
    house.city = values.value(u"city"_s).toString();
    if (!m_repository.save(house)) {
        setError(m_repository.errorString());
        return {};
    }
    load();
    return house.id;
}

QString HouseModel::removeText(const QString &id) const
{
    const House *house = findById(m_houses, id);
    if (!house)
        return {};
    QStringList lost;
    if (house->apartmentCount > 0)
        lost << (house->apartmentCount == 1 ? u"1 Wohnung"_s
                                            : u"allen %1 Wohnungen"_s.arg(house->apartmentCount));
    if (house->tenancyCount > 0)
        lost << u"allen eingetragenen Mietern"_s;
    if (house->statementCount > 0)
        lost << u"allen Abrechnungen"_s;
    if (house->waterSheetCount > 0)
        lost << u"allen Wasserständen"_s;
    if (lost.isEmpty())
        return u"„%1“ wird endgültig gelöscht."_s.arg(house->name);
    const QString last = lost.takeLast();
    const QString list = lost.isEmpty() ? last : lost.join(u", "_s) + u" und "_s + last;
    return u"„%1“ wird endgültig gelöscht, zusammen mit %2."_s.arg(house->name, list);
}

bool HouseModel::remove(const QString &id)
{
    if (!m_repository.remove(id)) {
        setError(m_repository.errorString());
        return false;
    }
    return load();
}

// --- Wohnungen ---

ApartmentModel::ApartmentModel(Database &database, QObject *parent)
    : NumberedModel(parent)
    , m_repository(database)
{
}

bool ApartmentModel::load(const QString &houseId)
{
    const auto apartments = m_repository.ofHouse(houseId, QDate::currentDate());
    if (!apartments) {
        setError(m_repository.errorString());
        return false;
    }
    m_houseId = houseId;
    QList<Row> rows;
    for (const Apartment &apartment : *apartments) {
        const QString tenant = apartment.currentTenant.isEmpty()
            ? u"Zurzeit nicht vermietet"_s
            : u"%1, seit %2"_s.arg(apartment.currentTenant, Format::date(apartment.currentSince));
        const QString area = apartment.areaCenti
            ? u"%1 m²"_s.arg(Format::area(*apartment.areaCenti))
            : u"Wohnfläche fehlt"_s;
        rows.append({apartment.id, apartment.name, tenant, area,
                     QString::number(apartment.number)});
    }
    setNumberedRows(rows);
    setError({});
    return true;
}

QVariantMap ApartmentModel::values(const QString &id)
{
    const auto apartment = m_repository.find(id, QDate::currentDate());
    if (!apartment)
        return {};
    return {{u"id"_s, apartment->id},
            {u"houseId"_s, apartment->houseId},
            {u"number"_s, QString::number(apartment->number)},
            {u"name"_s, apartment->name},
            {u"area"_s, apartment->areaCenti ? Format::area(*apartment->areaCenti) : QString()}};
}

QString ApartmentModel::save(const QVariantMap &values)
{
    Apartment apartment;
    apartment.id = values.value(u"id"_s).toString();
    apartment.houseId = m_houseId;
    apartment.name = values.value(u"name"_s).toString();
    apartment.number = values.value(u"number"_s).toInt();
    const QString area = values.value(u"area"_s).toString().trimmed();
    if (!area.isEmpty()) {
        apartment.areaCenti = Format::parseArea(area);
        if (!apartment.areaCenti) {
            setError(u"Die Wohnfläche ist keine gültige Zahl. Beispiel: 72,50"_s);
            return {};
        }
    }
    if (!m_repository.save(apartment)) {
        setError(m_repository.errorString());
        return {};
    }
    load(m_houseId);
    return apartment.id;
}

QString ApartmentModel::removeText(const QString &id)
{
    const auto apartment = m_repository.find(id, QDate::currentDate());
    if (!apartment)
        return {};
    return apartment->tenancyCount == 0
        ? u"„%1“ wird endgültig gelöscht."_s.arg(apartment->name)
        : u"„%1“ wird endgültig gelöscht, zusammen mit allen eingetragenen Mietern "
           u"und ihren Angaben in Abrechnungen und Wasserständen."_s.arg(
              apartment->name);
}

bool ApartmentModel::remove(const QString &id)
{
    if (!m_repository.remove(id)) {
        setError(m_repository.errorString());
        return false;
    }
    return m_houseId.isEmpty() || load(m_houseId);
}

// --- Mietverhältnisse ---

TenancyModel::TenancyModel(Database &database, QObject *parent)
    : ListModel(parent)
    , m_repository(database)
{
}

bool TenancyModel::load(const QString &apartmentId)
{
    const auto tenancies = m_repository.ofApartment(apartmentId);
    if (!tenancies) {
        setError(m_repository.errorString());
        return false;
    }
    m_apartmentId = apartmentId;
    m_tenancies = *tenancies;
    const QDate today = QDate::currentDate();
    // Was vor dem ersten eingetragenen Mieter war, ist nicht bekannt.
    const QList<Billing::Vacancy> gaps = m_tenancies.isEmpty()
        ? QList<Billing::Vacancy>()
        : Billing::vacancies(m_tenancies, m_tenancies.constLast().start);
    QList<Row> rows;
    // Zeilen ohne ID lassen sich nicht öffnen. Der neueste Eintrag steht oben, ein Leerstand
    // also über dem Mieter, der davor ausgezogen ist.
    const auto addVacancy = [&](const QString &afterTenancyId) {
        for (const Billing::Vacancy &gap : gaps) {
            if (gap.afterTenancyId != afterTenancyId)
                continue;
            const QString from = Format::date(gap.from);
            const bool upcoming = gap.from > today;
            const bool ended = gap.to && *gap.to < today;
            rows.append({{}, u"LEERSTAND"_s,
                         gap.to ? u"%1 bis %2"_s.arg(from, Format::date(*gap.to))
                                : (upcoming ? u"ab %1"_s : u"seit %1"_s).arg(from),
                         upcoming ? u"Zukünftig"_s : ended ? QString() : u"Aktuell"_s});
        }
    };
    for (const Tenancy &tenancy : std::as_const(m_tenancies)) {
        addVacancy(tenancy.id);
        const bool upcoming = tenancy.start > today;
        const bool ended = tenancy.end && *tenancy.end < today;
        const QString text = upcoming && !tenancy.end
            ? u"ab %1"_s.arg(Format::date(tenancy.start))
            : period(tenancy);
        rows.append({tenancy.id, tenancy.tenant, text,
                     upcoming ? u"Zukünftig"_s : ended ? u"Ausgezogen"_s : u"Aktuell"_s});
    }
    setRows(rows);
    setError({});
    return true;
}

QVariantMap TenancyModel::values(const QString &id) const
{
    const Tenancy *tenancy = findById(m_tenancies, id);
    if (!tenancy)
        return {};
    QVariantList changes;
    for (const PersonChange &change : tenancy->changes)
        changes.append(QVariantMap{{u"from"_s, Format::date(change.from)},
                                   {u"persons"_s, QString::number(change.persons)}});
    QString summary = period(*tenancy);
    if (const auto persons = currentPersons(*tenancy))
        summary += u"  ·  "_s + personsText(*persons);
    if (const QString payment = paymentText(*tenancy); !payment.isEmpty())
        summary += u"  ·  "_s + payment;
    QVariantMap firstPayment; // ab dem Einzug
    QVariantList laterPayments;
    for (const Payment &payment : tenancy->payments) {
        const QVariantMap map{{u"from"_s, Format::month(payment.from)},
                              {u"rent"_s, moneyText(payment.rentCents)},
                              {u"garage"_s, moneyText(payment.garageCents)},
                              {u"ancillary"_s, moneyText(payment.ancillaryCents)},
                              {u"heating"_s, moneyText(payment.heatingCents)}};
        if (payment.from.isValid())
            laterPayments.append(map);
        else
            firstPayment = map;
    }
    return {{u"id"_s, tenancy->id},
            {u"tenant"_s, tenancy->tenant},
            {u"summary"_s, summary},
            {u"persons"_s, tenancy->persons ? QString::number(*tenancy->persons) : QString()},
            {u"changes"_s, changes},
            {u"payment"_s, firstPayment},
            {u"paymentChanges"_s, laterPayments},
            {u"salutation"_s, tenancy->salutation},
            {u"title"_s, tenancy->title},
            {u"street"_s, tenancy->street},
            {u"town"_s, tenancy->town},
            {u"start"_s, Format::date(tenancy->start)},
            {u"end"_s, tenancy->end ? Format::date(*tenancy->end) : QString()}};
}

QString TenancyModel::save(const QVariantMap &values)
{
    Tenancy tenancy;
    tenancy.id = values.value(u"id"_s).toString();
    tenancy.apartmentId = m_apartmentId;
    tenancy.tenant = values.value(u"tenant"_s).toString();
    tenancy.salutation = values.value(u"salutation"_s).toString();
    tenancy.title = values.value(u"title"_s).toString();
    tenancy.street = values.value(u"street"_s).toString();
    tenancy.town = values.value(u"town"_s).toString();

    const QString start = values.value(u"start"_s).toString().trimmed();
    if (!start.isEmpty()) {
        const auto date = Format::parseDate(start);
        if (!date) {
            setError(u"Das Einzugsdatum ist ungültig. Beispiel: 01.04.2024"_s);
            return {};
        }
        tenancy.start = *date;
    }
    const QString end = values.value(u"end"_s).toString().trimmed();
    if (!end.isEmpty()) {
        tenancy.end = Format::parseDate(end);
        if (!tenancy.end) {
            setError(u"Das Auszugsdatum ist ungültig. Beispiel: 31.03.2024"_s);
            return {};
        }
    }
    const QString persons = values.value(u"persons"_s).toString().trimmed();
    if (!persons.isEmpty()) {
        tenancy.persons = parsePersons(persons);
        if (!tenancy.persons) {
            setError(u"Die Personenzahl beim Einzug ist ungültig. Beispiel: 2"_s);
            return {};
        }
    }
    const QVariantList changes = values.value(u"changes"_s).toList();
    for (const QVariant &entry : changes) {
        const QVariantMap map = entry.toMap();
        const QString from = map.value(u"from"_s).toString().trimmed();
        const QString count = map.value(u"persons"_s).toString().trimmed();
        if (from.isEmpty() && count.isEmpty())
            continue; // leere Zeile
        const auto date = Format::parseDate(from);
        const auto number = parsePersons(count);
        if (!date || !number) {
            setError(u"Bitte bei jeder Änderung der Personenzahl Datum und Anzahl eingeben. "
                     u"Beispiel: ab 01.06.2025, 3 Personen"_s);
            return {};
        }
        tenancy.changes.append({*date, *number});
    }
    const auto addPayment = [&](const QVariantMap &map, bool later) {
        Payment payment;
        const std::pair<QString, std::optional<qint64> *> fields[] = {
            {u"rent"_s, &payment.rentCents}, {u"garage"_s, &payment.garageCents},
            {u"ancillary"_s, &payment.ancillaryCents}, {u"heating"_s, &payment.heatingCents}};
        for (const auto &[key, cents] : fields) {
            const QString text = map.value(key).toString().trimmed();
            if (text.isEmpty())
                continue;
            *cents = Format::parseMoney(text);
            if (!*cents) {
                setError(u"Monatliche Zahlungen: „%1“ ist kein gültiger Betrag. "
                         u"Beispiel: 610,00"_s.arg(text));
                return false;
            }
        }
        if (later) {
            const QString from = map.value(u"from"_s).toString().trimmed();
            const auto month = Format::parseMonth(from);
            if (!month) {
                setError(u"Monatliche Zahlungen: Bitte bei jeder Änderung den Monat eingeben, ab "
                         u"dem sie gilt. Beispiel: 11.2026"_s);
                return false;
            }
            payment.from = *month;
        }
        if (later || !payment.isEmpty())
            tenancy.payments.append(payment);
        return true;
    };
    if (!addPayment(values.value(u"payment"_s).toMap(), false))
        return {};
    const QVariantList paymentChanges = values.value(u"paymentChanges"_s).toList();
    for (const QVariant &entry : paymentChanges) {
        if (!addPayment(entry.toMap(), true))
            return {};
    }
    if (!m_repository.save(tenancy)) {
        setError(m_repository.errorString());
        return {};
    }
    load(m_apartmentId);
    return tenancy.id;
}

QString TenancyModel::removeText(const QString &id) const
{
    const Tenancy *tenancy = findById(m_tenancies, id);
    if (!tenancy)
        return {};
    return u"Der Eintrag „%1“ (%2) wird endgültig gelöscht, zusammen mit seinen Angaben in "
           u"Abrechnungen und Wasserständen. Bei einem Auszug bitte nicht löschen, sondern das Auszugsdatum "
           u"eintragen."_s
        .arg(tenancy->tenant, period(*tenancy));
}

bool TenancyModel::remove(const QString &id)
{
    if (!m_repository.remove(id)) {
        setError(m_repository.errorString());
        return false;
    }
    return load(m_apartmentId);
}
