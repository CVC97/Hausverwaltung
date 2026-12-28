#include "IncomeModel.h"

#include "Format.h"

using namespace Qt::StringLiterals;

namespace {

QString euro(qint64 cents)
{
    return Format::money(cents) + u" €"_s;
}

QString moneyText(const std::optional<qint64> &cents, const QString &missing)
{
    return cents ? Format::money(*cents) : missing;
}

QVariantMap sumMap(const Income::Sum &sum)
{
    return {{u"rent"_s, Format::money(sum.rentCents)},
            {u"garage"_s, Format::money(sum.garageCents)},
            {u"ancillary"_s, Format::money(sum.ancillaryCents)},
            {u"total"_s, Format::money(sum.totalCents())}};
}

QVariantMap lineMap(const Income::Line &line)
{
    QStringList details;
    details << u"Nr. %1"_s.arg(line.apartment.number);
    if (line.apartment.areaCenti)
        details << Format::area(*line.apartment.areaCenti) + u" m²"_s;
    if (const auto price = line.centsPerSquareMeter())
        details << Format::money(*price) + u" €/m²"_s;
    QVariantMap map{{u"apartmentId"_s, line.apartment.id},
                    {u"tenancyId"_s, line.tenancy ? line.tenancy->id : QString()},
                    {u"title"_s, line.apartment.name + u"  ·  "_s
                                     + (line.tenancy ? line.tenancy->tenant : u"nicht vermietet"_s)},
                    {u"subtitle"_s, details.join(u"  ·  "_s)},
                    {u"change"_s, line.nextText()}};
    if (line.tenancy) {
        const Payment &payment = line.payment;
        map.insert(u"rent"_s, moneyText(payment.rentCents, u"fehlt"_s));
        map.insert(u"garage"_s, moneyText(payment.garageCents, u"–"_s));
        map.insert(u"ancillary"_s, moneyText(payment.ancillaryCents, u"fehlt"_s));
        map.insert(u"total"_s, payment.isEmpty() ? u"fehlt"_s : Format::money(payment.totalCents()));
    }
    return map;
}

} // namespace

IncomeModel::IncomeModel(Database &database, QObject *parent)
    : QObject(parent)
    , m_database(database)
{
}

QDate IncomeModel::dayOf(const QString &month)
{
    const QDate day = QDate::fromString(month + u"-01"_s, Qt::ISODate);
    return day.isValid() ? day : QDate::currentDate();
}

QVariantMap IncomeModel::of(const QString &houseId, const QString &month)
{
    QString error;
    const auto result = Income::load(m_database, houseId, dayOf(month), error);
    if (!result)
        return {{u"problems"_s, error}};
    QVariantList lines;
    for (const Income::Line &line : result->lines)
        lines.append(lineMap(line));
    const auto key = [](const QDate &day) { return day.toString(u"yyyy-MM"_s); };
    return {{u"month"_s, key(result->month)},
            {u"previous"_s, key(result->month.addMonths(-1))},
            {u"next"_s, key(result->month.addMonths(1))},
            {u"monthName"_s, Format::monthName(result->month)},
            {u"year"_s, QString::number(result->month.year())},
            {u"summary"_s, u"%1 im Monat"_s.arg(euro(result->monthSum.totalCents()))},
            {u"problems"_s, result->problems.isEmpty()
                                ? QString()
                                : u"Bitte beim Mieter ergänzen, sonst sind die Summen zu niedrig:\n"_s
                                      + result->problems.join(u'\n')},
            {u"lines"_s, lines},
            {u"monthSum"_s, sumMap(result->monthSum)},
            {u"yearSum"_s, sumMap(result->yearSum)},
            {u"yearRent"_s, euro(result->yearSum.rentCents + result->yearSum.garageCents)}};
}
