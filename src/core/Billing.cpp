#include "Billing.h"

#include "Format.h"

#include <algorithm>

namespace {

// amount × share / total, kaufmännisch gerundet. Alle Werte sind nicht negativ.
qint64 portion(qint64 amount, qint64 share, qint64 total)
{
    return (amount * share + total / 2) / total;
}

// Teilt den Zeitraum dort, wo sich die Personenzahl ändert.
QList<Billing::PersonSpan> personSpans(const Tenancy &tenancy, const QDate &from, const QDate &to)
{
    if (!tenancy.persons)
        return {};
    QList<Billing::PersonSpan> spans;
    int persons = *tenancy.persons;
    QDate begin = from;
    const auto add = [&](const QDate &next) { // next ist der erste Tag danach
        const int days = static_cast<int>(begin.daysTo(next));
        if (days <= 0)
            return;
        if (!spans.isEmpty() && spans.constLast().persons == persons)
            spans.last().days += days;
        else
            spans.append({persons, days});
        begin = next;
    };
    for (const PersonChange &change : tenancy.changes) {
        if (change.from > to)
            break;
        add(change.from);
        persons = change.persons;
    }
    add(to.addDays(1));
    return spans;
}

qint64 personDays(const Billing::Share &share)
{
    qint64 sum = 0;
    for (const Billing::PersonSpan &span : share.spans)
        sum += qint64(span.persons) * span.days;
    return sum;
}

// Ein Text für alle Lücken, damit man sie in einem Durchgang schließen kann.
QString missingText(const QString &what, const QStringList &names)
{
    return names.isEmpty() ? QString() : what + QStringLiteral(": ") + names.join(QStringLiteral(", "));
}

} // namespace

QString Billing::keyText(CostKey key)
{
    switch (key) {
    case CostKey::Unit:
        return QStringLiteral("Wohneinheit");
    case CostKey::Area:
        return QStringLiteral("Wohnfläche");
    case CostKey::Persons:
        return QStringLiteral("Personen × Tage");
    case CostKey::Water:
        return QStringLiteral("Wasserzähler");
    case CostKey::Heating:
        return QStringLiteral("Messdienst");
    }
    Q_UNREACHABLE_RETURN({});
}

bool Billing::inYear(const Tenancy &tenancy, int year)
{
    return tenancy.start <= QDate(year, 12, 31)
        && (!tenancy.end || *tenancy.end >= QDate(year, 1, 1));
}

QList<Tenancy> Billing::inYear(const QList<Tenancy> &tenancies, const QString &apartmentId, int year)
{
    QList<Tenancy> result;
    std::copy_if(tenancies.begin(), tenancies.end(), std::back_inserter(result),
                 [&](const Tenancy &tenancy) {
                     return tenancy.apartmentId == apartmentId && inYear(tenancy, year);
                 });
    std::sort(result.begin(), result.end(),
              [](const Tenancy &a, const Tenancy &b) { return a.start < b.start; });
    return result;
}

QList<Billing::Vacancy> Billing::vacancies(QList<Tenancy> tenancies, const QDate &from,
                                           const std::optional<QDate> &to)
{
    std::sort(tenancies.begin(), tenancies.end(),
              [](const Tenancy &a, const Tenancy &b) { return a.start < b.start; });
    QList<Vacancy> result;
    QString before;
    QDate begin = from; // der erste Tag, für den noch kein Mieter gefunden ist
    for (const Tenancy &tenancy : std::as_const(tenancies)) {
        if (tenancy.end && *tenancy.end < from)
            continue;
        if (to && tenancy.start > *to)
            break;
        if (tenancy.start > begin)
            result.append({before, begin, tenancy.start.addDays(-1)});
        if (!tenancy.end)
            return result;
        before = tenancy.id;
        begin = tenancy.end->addDays(1);
    }
    if (!to || begin <= *to)
        result.append({before, begin, to});
    return result;
}

bool Billing::everRented(const QList<Tenancy> &tenancies, const QString &apartmentId,
                         const QDate &day)
{
    return std::any_of(tenancies.begin(), tenancies.end(), [&](const Tenancy &tenancy) {
        return tenancy.apartmentId == apartmentId && tenancy.start <= day;
    });
}

QString Billing::vacantText(bool confirmed)
{
    return confirmed ? QStringLiteral("LEERSTAND") : QStringLiteral("KEIN MIETER EINGETRAGEN");
}

QString Billing::vacantText(const Apartment &apartment, const QList<Tenancy> &tenancies,
                            const QDate &day)
{
    return vacantText(everRented(tenancies, apartment.id, day)
                      || (apartment.vacantSince.isValid() && apartment.vacantSince <= day));
}

std::optional<Billing::Prepaid> Billing::agreedPrepaid(const Tenancy &tenancy, int year)
{
    if (!inYear(tenancy, year))
        return std::nullopt;
    const QDate from = std::max(tenancy.start, QDate(year, 1, 1));
    const QDate to = std::min(tenancy.end.value_or(QDate(year, 12, 31)), QDate(year, 12, 31));
    Prepaid sum;
    for (int month = from.month(); month <= to.month(); ++month) {
        const Payment *payment = tenancy.paymentAt(QDate(year, month, 1));
        if (!payment || !payment->ancillaryCents)
            return std::nullopt;
        // Ohne Nebenkosten gibt es nichts aufzuteilen.
        if (!payment->heatingCents && *payment->ancillaryCents != 0)
            return std::nullopt;
        const qint64 heating = payment->heatingCents.value_or(0);
        sum.heatingCents += heating;
        sum.operatingCents += *payment->ancillaryCents - heating;
    }
    return sum;
}

Billing::Result Billing::calculate(const Statement &statement, const QList<Apartment> &apartments,
                                   const QList<Tenancy> &tenancies,
                                   const QHash<QString, qint64> &metered)
{
    Result result;
    result.from = QDate(statement.year, 1, 1);
    result.to = QDate(statement.year, 12, 31);
    result.days = result.from.daysInYear();

    // Gesamtmengen. Fehlt dafür eine Angabe, lässt sich der Posten für niemanden berechnen.
    // Leer stehende Wohnungen zählen bei Einheiten und Fläche mit, bei Personen nicht.
    qint64 totalArea = 0;
    QStringList withoutArea;
    for (const Apartment &apartment : apartments) {
        if (apartment.areaCenti)
            totalArea += *apartment.areaCenti;
        else
            withoutArea.append(apartment.label());
    }

    qint64 allPersonDays = 0;
    qint64 heatingSum = 0;
    qint64 waterSum = 0;
    QStringList withoutPersons;
    QStringList withoutWater;
    QStringList withoutPrepaid;
    QStringList withoutTenant; // Zeiten, in denen vielleicht ein Mieter fehlt
    QHash<QString, qint64> areas;
    for (const Apartment &apartment : apartments) {
        areas.insert(apartment.id, apartment.areaCenti.value_or(0));
        const QList<Tenancy> here = inYear(tenancies, apartment.id, statement.year);
        const QList<Vacancy> gaps = vacancies(here, result.from, result.to);
        for (const Vacancy &gap : gaps) {
            VacantShare vacant;
            vacant.apartmentId = apartment.id;
            vacant.apartmentName = apartment.name;
            vacant.apartmentNumber = apartment.number;
            vacant.vacancy = gap;
            vacant.beforeFirst = !everRented(tenancies, apartment.id, gap.from);
            vacant.confirmed = !vacant.beforeFirst
                || (apartment.vacantSince.isValid() && apartment.vacantSince <= gap.from);
            if (!vacant.confirmed)
                withoutTenant.append(QStringLiteral("%1 (%2 bis %3)")
                                         .arg(apartment.label(), Format::date(gap.from),
                                              Format::date(*gap.to)));
            vacant.position = result.shares.size();
            vacant.position += std::count_if(here.begin(), here.end(), [&](const Tenancy &tenancy) {
                return tenancy.start < gap.from;
            });
            const auto heating = statement.vacancies.constFind(vacant.key());
            if (heating != statement.vacancies.constEnd()) {
                vacant.heatingCents = *heating;
                heatingSum += *heating;
            }
            result.vacancies.append(vacant);
        }
        for (const Tenancy &tenancy : here) {
            Share share;
            share.tenancy = tenancy;
            share.apartmentName = apartment.name;
            share.apartmentNumber = apartment.number;
            share.from = std::max(tenancy.start, result.from);
            share.to = std::min(tenancy.end.value_or(result.to), result.to);
            share.days = static_cast<int>(share.from.daysTo(share.to)) + 1;
            const TenantValues values = statement.tenants.value(tenancy.id);
            share.spans = personSpans(tenancy, share.from, share.to);
            allPersonDays += personDays(share);
            if (!tenancy.persons)
                withoutPersons.append(tenancy.tenant);
            share.agreed = agreedPrepaid(tenancy, statement.year);
            share.operatingPrepaidCents = values.operatingPrepaidCents;
            share.heatingPrepaidCents = values.heatingPrepaidCents;
            if (share.agreed && !share.operatingPrepaidCents)
                share.operatingPrepaidCents = share.agreed->operatingCents;
            if (share.agreed && !share.heatingPrepaidCents)
                share.heatingPrepaidCents = share.agreed->heatingCents;
            if (!share.operatingPrepaidCents || !share.heatingPrepaidCents)
                withoutPrepaid.append(tenancy.tenant);
            heatingSum += values.heatingCents.value_or(0);
            if (metered.contains(tenancy.id))
                share.meteredMilli = metered.value(tenancy.id);
            share.waterMilli = values.waterMilli ? values.waterMilli : share.meteredMilli;
            waterSum += share.waterMilli.value_or(0);
            if (!share.waterMilli)
                withoutWater.append(tenancy.tenant);
            result.shares.append(share);
        }
    }

    const QString areaMissing = missingText(QStringLiteral("Wohnfläche fehlt"), withoutArea);
    const QString personsMissing = missingText(QStringLiteral("Personenzahl fehlt"),
                                               withoutPersons);
    const QString waterMissing = missingText(QStringLiteral("Wasserverbrauch fehlt"), withoutWater);

    const auto addProblem = [&result](const QString &problem) {
        if (!problem.isEmpty() && !result.problems.contains(problem))
            result.problems.append(problem);
    };

    // Wer nicht eingetragen ist, fehlt bei den Personentagen und beim Verbrauch.
    const QString tenantMissing = missingText(QStringLiteral("Kein Mieter eingetragen"),
                                              withoutTenant);
    addProblem(tenantMissing);

    for (const Cost &cost : statement.costs) {
        result.totalCents += cost.amountCents.value_or(0);
        if (!cost.amountCents)
            addProblem(QStringLiteral("Betrag fehlt: %1").arg(cost.name));

        for (Share &share : result.shares) {
            const TenantValues values = statement.tenants.value(share.tenancy.id);
            Line line;
            line.cost = cost;
            if (!cost.amountCents) {
                line.missing = QStringLiteral("Betrag fehlt");
            } else {
                const qint64 amount = *cost.amountCents;
                switch (cost.key) {
                case CostKey::Unit:
                    line.share = 1;
                    line.total = apartments.size();
                    line.amountCents = portion(amount, share.days, line.total * result.days);
                    break;
                case CostKey::Area:
                    line.missing = areaMissing;
                    line.share = areas.value(share.tenancy.apartmentId);
                    line.total = totalArea;
                    if (line.missing.isEmpty())
                        line.amountCents = portion(amount, line.share * share.days,
                                                   line.total * result.days);
                    break;
                case CostKey::Persons:
                    line.missing = tenantMissing.isEmpty() ? personsMissing : tenantMissing;
                    addProblem(personsMissing); // beides nennen
                    line.share = personDays(share);
                    line.total = allPersonDays;
                    if (line.missing.isEmpty() && allPersonDays == 0)
                        line.missing = QStringLiteral("Personenzahl ist überall 0");
                    if (line.missing.isEmpty())
                        line.amountCents = portion(amount, line.share, line.total);
                    break;
                case CostKey::Water:
                    // Der Preis je m³ ergibt sich aus dem Verbrauch aller Mieter zusammen.
                    line.missing = tenantMissing.isEmpty() ? waterMissing : tenantMissing;
                    addProblem(waterMissing);
                    if (line.missing.isEmpty() && waterSum == 0)
                        line.missing = QStringLiteral("Wasserverbrauch ist überall 0");
                    line.share = share.waterMilli.value_or(0);
                    line.total = waterSum;
                    if (line.missing.isEmpty())
                        line.amountCents = portion(amount, line.share, line.total);
                    break;
                case CostKey::Heating:
                    if (!values.heatingCents)
                        line.missing = QStringLiteral("Heizkosten fehlen: %1")
                                           .arg(share.tenancy.tenant);
                    line.share = values.heatingCents.value_or(0);
                    line.total = amount;
                    line.amountCents = line.share;
                    break;
                }
                addProblem(line.missing);
            }
            if (line.missing.isEmpty())
                share.sumCents += line.amountCents;
            else
                share.complete = false;
            share.lines.append(line);
        }

        // Fehlt vor dem ersten Mieter vielleicht noch jemand, ist erst das zu klären.
        // Die Briefe der Mieter hängen davon nicht ab, deshalb gelten sie weiter als vollständig.
        if (cost.key == CostKey::Heating && cost.amountCents) {
            for (const VacantShare &vacant : std::as_const(result.vacancies)) {
                if (vacant.confirmed && !vacant.heatingCents)
                    addProblem(QStringLiteral("Heizkosten fehlen: Leerstand %1, %2 bis %3")
                                   .arg(Apartment::label(vacant.apartmentNumber,
                                                         vacant.apartmentName),
                                        Format::date(vacant.vacancy.from),
                                        Format::date(*vacant.vacancy.to)));
            }
        }

        // Tippfehler fallen am ehesten auf, wenn mehr verteilt würde, als da ist.
        if (cost.key == CostKey::Heating && cost.amountCents && heatingSum > *cost.amountCents)
            addProblem(QStringLiteral("Die einzelnen Heizkosten sind zusammen höher als der "
                                      "Gesamtbetrag: %1").arg(cost.name));
    }

    addProblem(missingText(QStringLiteral("Vorauszahlung fehlt"), withoutPrepaid));

    for (const Share &share : std::as_const(result.shares))
        result.distributedCents += share.sumCents;
    return result;
}
