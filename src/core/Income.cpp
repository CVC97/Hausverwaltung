#include "Income.h"

#include "Billing.h"
#include "Format.h"

namespace {

bool inMonth(const Tenancy &tenancy, const QDate &first)
{
    return tenancy.start < first.addMonths(1) && (!tenancy.end || *tenancy.end >= first);
}

Payment paymentIn(const Tenancy &tenancy, const QDate &first)
{
    const Payment *payment = tenancy.paymentAt(first);
    return payment ? *payment : Payment();
}

bool incomplete(const Payment &payment)
{
    return !payment.rentCents || !payment.ancillaryCents;
}

void addNames(QStringList &problems, const QString &what, const QStringList &names)
{
    if (!names.isEmpty())
        problems << what + QStringLiteral(": ") + names.join(QStringLiteral(", "));
}

} // namespace

std::optional<qint64> Income::Line::centsPerSquareMeter() const
{
    const qint64 area = apartment.areaCenti.value_or(0);
    if (!payment.rentCents || area == 0)
        return std::nullopt;
    return (*payment.rentCents * 100 + area / 2) / area;
}

QString Income::Line::nextText() const
{
    if (!next)
        return {};
    QStringList changes;
    const auto compare = [&changes](const QString &name, const std::optional<qint64> &before,
                                    const std::optional<qint64> &after) {
        if (before.value_or(0) != after.value_or(0))
            changes << QStringLiteral("%1 %2 €").arg(name, Format::money(after.value_or(0)));
    };
    compare(QStringLiteral("Kaltmiete"), payment.rentCents, next->rentCents);
    compare(QStringLiteral("Garage"), payment.garageCents, next->garageCents);
    compare(QStringLiteral("Nebenkosten"), payment.ancillaryCents, next->ancillaryCents);
    if (changes.isEmpty())
        return {};
    return QStringLiteral("ab %1: %2").arg(Format::month(next->from),
                                           changes.join(QStringLiteral(", ")));
}

void Income::Sum::add(const Payment &payment)
{
    rentCents += payment.rentCents.value_or(0);
    garageCents += payment.garageCents.value_or(0);
    ancillaryCents += payment.ancillaryCents.value_or(0);
}

Income::Yearly Income::yearly(const QDate &day, const QList<Tenancy> &tenancies)
{
    Yearly result;
    for (const Tenancy &tenancy : tenancies) {
        if (tenancy.start > day || (tenancy.end && *tenancy.end < day))
            continue;
        const Payment payment = paymentIn(tenancy, day);
        result.cents += 12 * (payment.rentCents.value_or(0) + payment.garageCents.value_or(0));
        result.complete = result.complete && payment.rentCents;
    }
    return result;
}

Income::Result Income::evaluate(const QDate &day, const QList<Apartment> &apartments,
                                const QList<Tenancy> &tenancies)
{
    Result result;
    result.month = QDate(day.year(), day.month(), 1);
    QStringList withoutPayment;
    QStringList withoutRent;
    QStringList withoutAncillary;
    QStringList yearIncomplete; // nur in anderen Monaten
    for (const Apartment &apartment : apartments) {
        result.areaCenti += apartment.areaCenti.value_or(0);
        bool rented = false;
        const QList<Tenancy> here = Billing::inYear(tenancies, apartment.id, day.year());
        for (const Tenancy &tenancy : here) {
            bool missing = false;
            for (int month = 1; month <= 12; ++month) {
                const QDate first(day.year(), month, 1);
                if (!inMonth(tenancy, first))
                    continue;
                const Payment payment = paymentIn(tenancy, first);
                result.yearSum.add(payment);
                missing = missing || incomplete(payment);
            }
            if (!inMonth(tenancy, result.month)) {
                if (missing)
                    yearIncomplete << tenancy.tenant;
                continue;
            }
            rented = true;
            Line line{apartment, tenancy, paymentIn(tenancy, result.month), {}};
            for (const Payment &payment : tenancy.payments) {
                if (payment.from.isValid() && payment.from > result.month) {
                    line.next = payment;
                    break;
                }
            }
            result.monthSum.add(line.payment);
            if (!line.payment.rentCents && !line.payment.ancillaryCents)
                withoutPayment << tenancy.tenant;
            else if (!line.payment.rentCents)
                withoutRent << tenancy.tenant;
            else if (!line.payment.ancillaryCents)
                withoutAncillary << tenancy.tenant;
            else if (missing)
                yearIncomplete << tenancy.tenant;
            result.lines.append(line);
        }
        if (!rented)
            result.lines.append({apartment, {}, {}, {},
                                 Billing::vacantText(apartment, tenancies, result.month)});
    }
    addNames(result.problems, QStringLiteral("Monatsbeträge fehlen"), withoutPayment);
    addNames(result.problems, QStringLiteral("Kaltmiete fehlt"), withoutRent);
    addNames(result.problems, QStringLiteral("Nebenkosten fehlen"), withoutAncillary);
    addNames(result.problems,
             QStringLiteral("In anderen Monaten von %1 fehlen Beträge").arg(day.year()),
             yearIncomplete);
    return result;
}

std::optional<Income::Result> Income::load(Database &database, const QString &houseId,
                                           const QDate &day, QString &error)
{
    ApartmentRepository apartmentRepository(database);
    const auto apartments = apartmentRepository.ofHouse(houseId, QDate::currentDate());
    if (!apartments) {
        error = apartmentRepository.errorString();
        return std::nullopt;
    }
    TenancyRepository tenancyRepository(database);
    const auto tenancies = tenancyRepository.ofHouse(houseId);
    if (!tenancies) {
        error = tenancyRepository.errorString();
        return std::nullopt;
    }
    return evaluate(day, *apartments, *tenancies);
}
