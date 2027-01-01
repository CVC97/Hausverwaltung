#include "WaterModel.h"

#include "Billing.h"
#include "Format.h"
#include "WaterTable.h"

#include <QUuid>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

const QString mainKey = u"main"_s;
const QString mainName = u"Hauptwasseruhr"_s;
const QString mainMeterName = u"Haus"_s; // Bezeichnung der vorgeschlagenen Zeile

QString volumeText(const std::optional<qint64> &milli)
{
    return milli ? Format::volume(*milli) : QString();
}

QString withUnit(const std::optional<qint64> &milli)
{
    return milli ? Format::volume(*milli) + u" m³"_s : QString();
}

bool movedIn(const Tenancy &tenancy, int year)
{
    return tenancy.start > QDate(year, 1, 1);
}

bool movedOut(const Tenancy &tenancy, int year)
{
    return tenancy.end && *tenancy.end < QDate(year, 12, 31);
}

QVariantList lineTexts(const QList<Water::Line> &lines)
{
    QVariantList result;
    for (const Water::Line &line : lines) {
        const auto consumption = line.consumption();
        result.append(QVariantMap{
            {u"name"_s, line.name},
            {u"number"_s, line.number},
            {u"start"_s, line.startMilli ? volumeText(line.startMilli) : u"fehlt"_s},
            {u"end"_s, line.endMilli ? volumeText(line.endMilli) : u"fehlt"_s},
            {u"consumption"_s, consumption ? withUnit(consumption)
                                           : line.tooLow() ? u"prüfen"_s : u"–"_s}});
    }
    return result;
}

QVariantMap checkTexts(const Water::Result &result)
{
    if (result.mainLines.isEmpty())
        return {};
    return {{u"sum"_s, WaterTable::assignedText(result)}, {u"rest"_s, WaterTable::restText(result)}};
}

QVariantMap meterValues(const QString &id, const QString &apartmentId, const QString &name,
                        const QString &number, const QVariantMap &readings = {})
{
    return {{u"id"_s, id},
            {u"apartmentId"_s, apartmentId},
            {u"name"_s, name},
            {u"number"_s, number},
            {u"readings"_s, readings}};
}

QVariantMap readingValues(const WaterReading &reading)
{
    return {{u"start"_s, volumeText(reading.startMilli)}, {u"end"_s, volumeText(reading.endMilli)}};
}

// Beschriftung der beiden Stände, bei einem Mieterwechsel ohne Jahr.
QString startLabel(const Tenancy &tenancy, int year)
{
    return movedIn(tenancy, year) ? u"Einzug"_s : u"Stand %1"_s.arg(year - 1);
}

QString endLabel(const Tenancy &tenancy, int year)
{
    return movedOut(tenancy, year) ? u"Auszug"_s : u"Stand %1"_s.arg(year);
}

// „EG links“ oder „EG links, 01.04.2025 bis 31.10.2025“, wenn er nicht das ganze Jahr hier war.
// Wie in der Abrechnung.
QString placeText(const QString &apartment, const Tenancy &tenancy, int year)
{
    if (!movedIn(tenancy, year) && !movedOut(tenancy, year))
        return apartment;
    return u"%1, %2 bis %3"_s.arg(
        apartment, Format::date(std::max(tenancy.start, QDate(year, 1, 1))),
        Format::date(movedOut(tenancy, year) ? *tenancy.end : QDate(year, 12, 31)));
}

std::optional<int> parseYear(const QString &text)
{
    bool ok = false;
    const int year = text.trimmed().toInt(&ok);
    return ok && year >= 1900 && year <= 9999 ? std::optional(year) : std::nullopt;
}

} // namespace

WaterModel::WaterModel(Database &database, QObject *parent)
    : ListModel(parent)
    , m_repository(database)
    , m_apartments(database)
    , m_tenancies(database)
{
}

bool WaterModel::load(const QString &houseId, bool withResults)
{
    const auto sheets = m_repository.ofHouse(houseId);
    if (!sheets) {
        setError(m_repository.errorString());
        return false;
    }
    m_houseId = houseId;
    m_sheets = *sheets;
    QString error;
    QList<Row> rows;
    for (const WaterSheet &sheet : std::as_const(m_sheets)) {
        Row row{sheet.id, QString::number(sheet.year), {}, {}};
        if (withResults) {
            const auto complete = m_repository.find(sheet.id);
            const auto result = complete ? m_repository.evaluate(*complete) : std::nullopt;
            if (result) {
                row.subtitle = u"Gesamtverbrauch "_s + withUnit(result->totalMilli);
                row.detail = result->problems.isEmpty() ? u"vollständig"_s : u"unvollständig"_s;
            } else {
                error = m_repository.errorString();
            }
        }
        rows.append(row);
    }
    setRows(rows);
    setError(error);
    return true;
}

QVariantList WaterModel::years() const
{
    QVariantList result;
    for (const WaterSheet &sheet : m_sheets)
        result.append(QVariantMap{{u"id"_s, sheet.id}, {u"text"_s, QString::number(sheet.year)}});
    return result;
}

QVariantMap WaterModel::sheet(const QString &id)
{
    const auto sheet = m_repository.find(id);
    const auto result = sheet ? m_repository.evaluate(*sheet) : std::nullopt;
    if (!result)
        return {{u"problems"_s, m_repository.errorString()}};
    QVariantList shares;
    if (!result->mainLines.isEmpty())
        shares.append(QVariantMap{
            {u"tenant"_s, mainName},
            {u"apartmentNumber"_s, QString()},
            {u"place"_s, u"Ganzes Haus"_s},
            {u"startLabel"_s, u"Stand %1"_s.arg(sheet->year - 1)},
            {u"endLabel"_s, u"Stand %1"_s.arg(sheet->year)},
            {u"sum"_s, result->mainMilli ? withUnit(result->mainMilli) : u"unvollständig"_s},
            {u"lines"_s, lineTexts(result->mainLines)}});
    for (const Water::Share &share : result->shares) {
        shares.append(QVariantMap{
            {u"place"_s, placeText(share.apartmentName, share.tenancy, sheet->year)},
            {u"apartmentNumber"_s, QString::number(share.apartmentNumber)},
            {u"tenant"_s, share.tenancy.tenant},
            {u"startLabel"_s, startLabel(share.tenancy, sheet->year)},
            {u"endLabel"_s, endLabel(share.tenancy, sheet->year)},
            {u"sum"_s, share.sumMilli ? withUnit(share.sumMilli) : u"unvollständig"_s},
            {u"lines"_s, lineTexts(share.lines)}});
    }
    return {{u"check"_s, checkTexts(*result)},
            {u"summary"_s, u"Gesamtverbrauch %1"_s.arg(withUnit(result->totalMilli))
                               + (result->problems.isEmpty() ? QString() : u" (vorläufig)"_s)},
            {u"problems"_s, result->problems.isEmpty()
                                ? QString()
                                : u"Bitte ergänzen oder prüfen:\n"_s + result->problems.join(u'\n')},
            {u"shares"_s, shares}};
}

QVariantMap WaterModel::values(const QString &id)
{
    const auto sheet = m_repository.find(id);
    if (!sheet)
        return {};
    QVariantList meters;
    for (const WaterMeter &meter : sheet->meters) {
        QVariantMap readings;
        for (auto it = meter.readings.begin(); it != meter.readings.end(); ++it)
            readings.insert(it.key(), readingValues(*it));
        meters.append(meterValues(meter.id, meter.apartmentId, meter.name, meter.number, readings));
    }
    addMainMeters(meters, *sheet);
    return {{u"id"_s, sheet->id},
            {u"year"_s, QString::number(sheet->year)},
            {u"meters"_s, meters}};
}

void WaterModel::addMainMeters(QVariantList &meters, const WaterSheet &sheet)
{
    for (const MainMeter &meter : sheet.mainMeters)
        meters.append(meterValues(meter.id, mainKey, meter.name, meter.number,
                                  {{mainKey, readingValues(meter.reading)}}));
    if (!sheet.mainMeters.isEmpty())
        return;
    const auto before = std::find_if(m_sheets.begin(), m_sheets.end(), [&](const WaterSheet &s) {
        return s.year == sheet.year - 1;
    });
    const auto previous = before != m_sheets.end() ? m_repository.find(before->id) : std::nullopt;
    if (previous && !previous->mainMeters.isEmpty()) {
        for (const MainMeter &meter : previous->mainMeters)
            meters.append(meterValues(meter.id, mainKey, meter.name, meter.number));
    } else {
        meters.append(meterValues(newMeterId(), mainKey, mainMeterName, {}));
    }
}

QVariantMap WaterModel::defaults()
{
    QVariantList meters;
    if (!m_sheets.isEmpty()) {
        const auto last = m_repository.find(m_sheets.constFirst().id);
        if (last) {
            for (const WaterMeter &meter : last->meters)
                meters.append(meterValues(meter.id, meter.apartmentId, meter.name, meter.number));
            addMainMeters(meters, {{}, m_houseId, last->year + 1, {}});
            return {{u"year"_s, QString::number(last->year + 1)}, {u"meters"_s, meters}};
        }
    }
    // Beim allerersten Mal die beiden Zähler aus der Liste des Auftraggebers.
    const QVariantList apartments = this->apartments();
    for (const QVariant &apartment : apartments) {
        for (const QString &name : {u"Bad"_s, u"Keller"_s})
            meters.append(
                meterValues(newMeterId(), apartment.toMap().value(u"id"_s).toString(), name, {}));
    }
    addMainMeters(meters, {});
    return {{u"year"_s, QString::number(QDate::currentDate().year() - 1)}, {u"meters"_s, meters}};
}

QVariantList WaterModel::apartments()
{
    const auto apartments = m_apartments.ofHouse(m_houseId, QDate::currentDate());
    if (!apartments)
        return {};
    QVariantList result;
    for (const Apartment &apartment : *apartments)
        result.append(QVariantMap{{u"id"_s, apartment.id},
                                  {u"name"_s, apartment.name},
                                  {u"number"_s, QString::number(apartment.number)}});
    return result;
}

QString WaterModel::mainId() const
{
    return mainKey;
}

QVariantList WaterModel::tenants(const QString &year)
{
    const auto number = parseYear(year);
    const auto apartments = m_apartments.ofHouse(m_houseId, QDate::currentDate());
    const auto tenancies = m_tenancies.ofHouse(m_houseId);
    if (!number || !apartments || !tenancies)
        return {};
    QVariantList result{QVariantMap{{u"id"_s, mainKey},
                                    {u"apartmentId"_s, mainKey},
                                    {u"tenant"_s, mainName},
                                    {u"place"_s, QString()},
                                    {u"startLabel"_s, u"Stand %1"_s.arg(*number - 1)},
                                    {u"endLabel"_s, u"Stand %1"_s.arg(*number)}}};
    for (const Apartment &apartment : *apartments) {
        const QList<Tenancy> here = Billing::inYear(*tenancies, apartment.id, *number);
        for (const Tenancy &tenancy : here)
            result.append(QVariantMap{{u"id"_s, tenancy.id},
                                      {u"apartmentId"_s, apartment.id},
                                      {u"tenant"_s, tenancy.tenant},
                                      {u"place"_s, placeText(apartment.name, tenancy, *number)},
                                      {u"startLabel"_s, startLabel(tenancy, *number)},
                                      {u"endLabel"_s, endLabel(tenancy, *number)}});
    }
    return result;
}

QVariantMap WaterModel::vacantTexts(const QString &year)
{
    const auto number = parseYear(year);
    const auto apartments = m_apartments.ofHouse(m_houseId, QDate::currentDate());
    const auto tenancies = m_tenancies.ofHouse(m_houseId);
    if (!number || !apartments || !tenancies)
        return {};
    QVariantMap result;
    for (const Apartment &apartment : *apartments)
        result.insert(apartment.id,
                      Billing::vacantText(apartment, *tenancies, QDate(*number, 1, 1)));
    return result;
}

QVariantMap WaterModel::previous(const QString &id, const QString &year)
{
    const auto number = parseYear(year);
    if (!number)
        return {};
    const auto it = std::find_if(m_sheets.begin(), m_sheets.end(), [&](const WaterSheet &sheet) {
        return sheet.year == *number - 1 && sheet.id != id;
    });
    if (it == m_sheets.end())
        return {};
    // Ein leeres Blatt mit denselben Zählern: Darin gelten überall die letzten Stände.
    auto blank = m_repository.find(it->id);
    if (!blank)
        return {};
    blank->id = id;
    blank->year = *number;
    for (WaterMeter &meter : blank->meters)
        meter.readings.clear();
    for (MainMeter &meter : blank->mainMeters)
        meter.reading = {};
    const auto evaluated = m_repository.evaluate(*blank);
    QVariantMap result;
    if (!evaluated)
        return result;
    const auto add = [&result](const QList<Water::Line> &lines) {
        for (const Water::Line &line : lines) {
            if (line.previousMilli)
                result.insert(line.meterId, volumeText(line.previousMilli));
        }
    };
    add(evaluated->mainLines);
    for (const Water::Share &share : evaluated->shares)
        add(share.lines);
    return result;
}

QString WaterModel::newMeterId() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QVariantMap WaterModel::consumption(const QString &start, const QString &end) const
{
    const Water::Line line{{}, {}, {}, Format::parseVolume(start), {}, Format::parseVolume(end)};
    return {{u"text"_s, withUnit(line.consumption())}, {u"tooLow"_s, line.tooLow()}};
}

WaterSheet WaterModel::parse(const QVariantMap &values, QString &problem)
{
    WaterSheet sheet;
    sheet.id = values.value(u"id"_s).toString();
    sheet.houseId = m_houseId;
    const QString year = values.value(u"year"_s).toString();
    sheet.year = parseYear(year).value_or(0);

    const QVariantList tenants = this->tenants(year);
    const QVariantList meters = values.value(u"meters"_s).toList();
    for (const QVariant &entry : meters) {
        const QVariantMap map = entry.toMap();
        WaterMeter meter{map.value(u"id"_s).toString(), map.value(u"apartmentId"_s).toString(),
                         map.value(u"name"_s).toString().trimmed(),
                         map.value(u"number"_s).toString().trimmed()};
        const QVariantMap readings = map.value(u"readings"_s).toMap();
        for (const QVariant &item : tenants) {
            const QVariantMap tenant = item.toMap();
            if (tenant.value(u"apartmentId"_s).toString() != meter.apartmentId)
                continue;
            const QString id = tenant.value(u"id"_s).toString();
            const QVariantMap reading = readings.value(id).toMap();
            const QString start = reading.value(u"start"_s).toString().trimmed();
            const QString end = reading.value(u"end"_s).toString().trimmed();
            const WaterReading result{Format::parseVolume(start), Format::parseVolume(end)};
            if (problem.isEmpty()
                && ((!start.isEmpty() && !result.startMilli) || (!end.isEmpty() && !result.endMilli)))
                problem = u"Ein Zählerstand von „%1“ ist ungültig. Beispiel: 82 oder 82,5"_s
                              .arg(tenant.value(u"tenant"_s).toString());
            if (result.startMilli || result.endMilli)
                meter.readings.insert(id, result);
        }
        if (meter.name.isEmpty() && meter.number.isEmpty() && meter.readings.isEmpty())
            continue; // leere Zeile
        if (meter.apartmentId == mainKey)
            sheet.mainMeters.append(
                {meter.id, meter.name, meter.number, meter.readings.value(mainKey)});
        else
            sheet.meters.append(meter);
    }
    return sheet;
}

QVariantMap WaterModel::mainCheck(const QVariantMap &values)
{
    QString ignored;
    const WaterSheet sheet = parse(values, ignored);
    const auto result = sheet.year > 0 ? m_repository.evaluate(sheet) : std::nullopt;
    return result ? checkTexts(*result) : QVariantMap();
}

QString WaterModel::save(const QVariantMap &values)
{
    const auto fail = [this](const QString &message) {
        setError(message);
        return QString();
    };

    QString problem;
    WaterSheet sheet = parse(values, problem);
    if (!problem.isEmpty())
        return fail(problem);

    // Nur Abweichungen speichern: So wirkt eine Korrektur im Vorjahr auch hier.
    const auto evaluated = m_repository.evaluate(sheet);
    if (!evaluated)
        return fail(m_repository.errorString());
    for (const Water::Share &share : evaluated->shares) {
        for (const Water::Line &line : share.lines) {
            if (!line.previousMilli || line.startMilli != line.previousMilli)
                continue;
            for (WaterMeter &meter : sheet.meters) {
                const auto it = meter.id == line.meterId ? meter.readings.find(share.tenancy.id)
                                                         : meter.readings.end();
                if (it != meter.readings.end())
                    it->startMilli.reset();
            }
        }
    }

    for (const Water::Line &line : evaluated->mainLines) {
        const auto it = std::find_if(sheet.mainMeters.begin(), sheet.mainMeters.end(),
                                     [&](const MainMeter &m) { return m.id == line.meterId; });
        // Die vorgeschlagene Zeile, mit der nichts gemacht wurde.
        if (line.name == mainMeterName && line.number.isEmpty() && !line.startMilli && !line.endMilli)
            sheet.mainMeters.erase(it);
        else if (line.previousMilli && line.startMilli == line.previousMilli)
            it->reading.startMilli.reset();
    }

    if (!m_repository.save(sheet))
        return fail(m_repository.errorString());
    load(m_houseId);
    return sheet.id;
}

QString WaterModel::removeText(const QString &id) const
{
    for (const WaterSheet &sheet : m_sheets) {
        if (sheet.id == id)
            return u"Die Wasserstände %1 werden für alle Wohnungen des Hauses endgültig gelöscht. "
                   u"Der Verbrauch fehlt dann auch in der Abrechnung %1, falls er dort nicht von "
                   u"Hand eingetragen ist."_s.arg(sheet.year);
    }
    return {};
}

bool WaterModel::remove(const QString &id)
{
    if (!m_repository.remove(id)) {
        setError(m_repository.errorString());
        return false;
    }
    return load(m_houseId);
}
