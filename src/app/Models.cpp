#include "Models.h"

#include "Format.h"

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

} // namespace

// --- Häuser ---

HouseModel::HouseModel(Database &database, QObject *parent)
    : ListModel(parent)
    , m_repository(database)
    , m_apartments(database)
{
}

bool HouseModel::load()
{
    const auto houses = m_repository.all();
    if (!houses) {
        setError(m_repository.errorString());
        return false;
    }
    const auto vacant = m_apartments.vacantCount(QDate::currentDate());
    if (!vacant) {
        setError(m_apartments.errorString());
        return false;
    }
    m_houses = *houses;
    QList<Row> rows;
    int apartmentCount = 0;
    for (const House &house : std::as_const(m_houses)) {
        rows.append({house.id, house.name, address(house),
                     apartmentCountText(house.apartmentCount)});
        apartmentCount += house.apartmentCount;
    }
    setRows(rows);

    QStringList summary;
    if (!m_houses.isEmpty())
        summary << (count() == 1 ? u"1 Haus"_s : u"%1 Häuser"_s.arg(count()))
                << apartmentCountText(apartmentCount);
    if (*vacant > 0)
        summary << u"%1 nicht vermietet"_s.arg(*vacant);
    m_summary = summary.join(u"  ·  "_s);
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
    if (house->apartmentCount == 0)
        return u"„%1“ wird endgültig gelöscht."_s.arg(house->name);
    if (house->tenancyCount == 0)
        return u"„%1“ wird endgültig gelöscht, zusammen mit %2."_s.arg(
            house->name,
            house->apartmentCount == 1 ? u"1 Wohnung"_s
                                       : u"allen %1 Wohnungen"_s.arg(house->apartmentCount));
    return u"„%1“ wird endgültig gelöscht, zusammen mit %2 und allen eingetragenen Mietern."_s.arg(
        house->name,
        house->apartmentCount == 1 ? u"1 Wohnung"_s
                                   : u"allen %1 Wohnungen"_s.arg(house->apartmentCount));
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
    : ListModel(parent)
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
        rows.append({apartment.id, apartment.name, tenant, area});
    }
    setRows(rows);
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
            {u"name"_s, apartment->name},
            {u"area"_s, apartment->areaCenti ? Format::area(*apartment->areaCenti) : QString()}};
}

QString ApartmentModel::save(const QVariantMap &values)
{
    Apartment apartment;
    apartment.id = values.value(u"id"_s).toString();
    apartment.houseId = m_houseId;
    apartment.name = values.value(u"name"_s).toString();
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
        : u"„%1“ wird endgültig gelöscht, zusammen mit allen eingetragenen Mietern."_s.arg(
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
    QList<Row> rows;
    for (const Tenancy &tenancy : std::as_const(m_tenancies)) {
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
    return {{u"id"_s, tenancy->id},
            {u"tenant"_s, tenancy->tenant},
            {u"start"_s, Format::date(tenancy->start)},
            {u"end"_s, tenancy->end ? Format::date(*tenancy->end) : QString()}};
}

QString TenancyModel::save(const QVariantMap &values)
{
    Tenancy tenancy;
    tenancy.id = values.value(u"id"_s).toString();
    tenancy.apartmentId = m_apartmentId;
    tenancy.tenant = values.value(u"tenant"_s).toString();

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
    return u"Der Eintrag „%1“ (%2) wird endgültig gelöscht. Bei einem Auszug bitte nicht "
           "löschen, sondern das Auszugsdatum eintragen."_s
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
