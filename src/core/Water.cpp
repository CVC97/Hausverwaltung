#include "Water.h"

#include "Billing.h"

#include <algorithm>

namespace {

// Letzter Stand, der in dem Jahr abgelesen wurde, egal bei welchem Mieter.
std::optional<qint64> lastReading(const WaterSheet &sheet, const QString &meterId,
                                  const QList<Tenancy> &tenancies)
{
    const auto meter = std::find_if(sheet.meters.begin(), sheet.meters.end(),
                                    [&](const WaterMeter &m) { return m.id == meterId; });
    if (meter == sheet.meters.end())
        return std::nullopt;
    const QList<Tenancy> here = Billing::inYear(tenancies, meter->apartmentId, sheet.year);
    return here.isEmpty() ? std::nullopt : meter->readings.value(here.constLast().id).endMilli;
}

void addNames(QStringList &problems, const QString &what, const QStringList &names)
{
    if (!names.isEmpty())
        problems << what + QStringLiteral(": ") + names.join(QStringLiteral(", "));
}

} // namespace

Water::Result Water::evaluate(const WaterSheet &sheet, const WaterSheet *previous,
                              const QList<Apartment> &apartments, const QList<Tenancy> &tenancies)
{
    Result result;
    QStringList withoutMeter;
    QStringList incomplete;
    QStringList tooLow;
    for (const Apartment &apartment : apartments) {
        QHash<QString, std::optional<qint64>> last; // je Zähler
        for (const WaterMeter &meter : sheet.meters) {
            if (previous && meter.apartmentId == apartment.id)
                last.insert(meter.id, lastReading(*previous, meter.id, tenancies));
        }
        const QList<Tenancy> here = Billing::inYear(tenancies, apartment.id, sheet.year);
        for (const Tenancy &tenancy : here) {
            Share share;
            share.tenancy = tenancy;
            share.apartmentName = apartment.name;
            share.apartmentNumber = apartment.number;
            share.from = std::max(tenancy.start, QDate(sheet.year, 1, 1));
            share.to = std::min(tenancy.end.value_or(QDate(sheet.year, 12, 31)),
                                QDate(sheet.year, 12, 31));
            qint64 sum = 0;
            bool complete = true;
            for (const WaterMeter &meter : sheet.meters) {
                if (meter.apartmentId != apartment.id)
                    continue;
                const WaterReading reading = meter.readings.value(tenancy.id);
                Line line{meter.id, meter.name, meter.number, reading.startMilli,
                          last.value(meter.id), reading.endMilli};
                if (!line.startMilli)
                    line.startMilli = line.previousMilli;
                last[meter.id] = line.endMilli;
                if (line.tooLow())
                    tooLow << QStringLiteral("%1 (%2)").arg(tenancy.tenant, meter.name);
                const auto consumption = line.consumption();
                complete = complete && consumption;
                sum += consumption.value_or(0);
                share.lines.append(line);
            }
            if (share.lines.isEmpty())
                withoutMeter << tenancy.tenant;
            else if (complete)
                share.sumMilli = sum;
            else if (std::any_of(share.lines.begin(), share.lines.end(), [](const Line &line) {
                         return !line.startMilli || !line.endMilli;
                     }))
                incomplete << tenancy.tenant;
            result.totalMilli += sum;
            result.shares.append(share);
        }
    }
    qint64 mainSum = 0;
    bool mainComplete = !sheet.mainMeters.isEmpty();
    for (const MainMeter &meter : sheet.mainMeters) {
        Line line{meter.id, meter.name, meter.number, meter.reading.startMilli, {},
                  meter.reading.endMilli};
        if (previous) {
            for (const MainMeter &before : previous->mainMeters) {
                if (before.id == meter.id)
                    line.previousMilli = before.reading.endMilli;
            }
        }
        if (!line.startMilli)
            line.startMilli = line.previousMilli;
        const auto consumption = line.consumption();
        mainComplete = mainComplete && consumption;
        mainSum += consumption.value_or(0);
        result.mainLines.append(line);
    }
    if (mainComplete)
        result.mainMilli = mainSum;
    addNames(result.problems, QStringLiteral("Stand fehlt"), incomplete);
    addNames(result.problems, QStringLiteral("Neuer Stand niedriger als der alte"), tooLow);
    addNames(result.problems, QStringLiteral("Kein Zähler eingetragen"), withoutMeter);
    return result;
}
