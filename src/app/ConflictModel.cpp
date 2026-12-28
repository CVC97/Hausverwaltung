#include "ConflictModel.h"

#include "Format.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

// Nennt die Abweichung, falls es eine gibt.
void addMoney(QStringList &details, const QString &name, const std::optional<qint64> &entered,
              qint64 agreed)
{
    if (entered && *entered != agreed)
        details << u"%1: eingetragen %2 €, vereinbart %3 €"_s
                       .arg(name, Format::money(*entered), Format::money(agreed));
}

QStringList detailsOf(const Deviation &deviation)
{
    QStringList details;
    if (!deviation.sheetId.isEmpty())
        return {u"Zähler %1: Anfangsstand %2 m³, zuletzt abgelesen %3 m³"_s
                    .arg(deviation.meterName, Format::volume(deviation.startMilli),
                         Format::volume(deviation.previousMilli))};
    if (deviation.agreed) {
        addMoney(details, u"Vorauszahlung Betriebskosten"_s, deviation.operatingCents,
                 deviation.agreed->operatingCents);
        addMoney(details, u"Vorauszahlung Heizkosten"_s, deviation.heatingCents,
                 deviation.agreed->heatingCents);
    }
    if (deviation.waterMilli && deviation.meteredMilli
        && *deviation.waterMilli != *deviation.meteredMilli)
        details << u"Wasserverbrauch: eingetragen %1 m³, abgelesen %2 m³"_s
                       .arg(Format::volume(*deviation.waterMilli),
                            Format::volume(*deviation.meteredMilli));
    return details;
}

} // namespace

ConflictModel::ConflictModel(Database &database, QObject *parent)
    : QObject(parent)
    , m_repository(database)
{
}

int ConflictModel::openCount() const
{
    return static_cast<int>(std::count_if(m_deviations.begin(), m_deviations.end(),
                                          [](const Deviation &d) { return !d.cleared; }));
}

QVariantList ConflictModel::list(bool cleared) const
{
    QVariantList result;
    for (qsizetype i = 0; i < m_deviations.size(); ++i) {
        const Deviation &deviation = m_deviations.at(i);
        if (deviation.cleared != cleared)
            continue;
        const bool reading = !deviation.sheetId.isEmpty();
        result.append(QVariantMap{
            {u"key"_s, static_cast<int>(i)},
            {u"title"_s, u"%1, %2 %3"_s.arg(deviation.tenant,
                                            reading ? u"Wasserstände"_s : u"Abrechnung"_s)
                             .arg(deviation.year)},
            {u"place"_s, deviation.houseName + u", "_s + deviation.apartmentName},
            {u"details"_s, detailsOf(deviation).join(u'\n')},
            {u"openText"_s, reading ? u"Zu den Wasserständen"_s : u"Zur Abrechnung"_s},
            {u"houseId"_s, deviation.houseId},
            {u"apartmentId"_s, deviation.apartmentId},
            {u"tenancyId"_s, deviation.tenancyId},
            {u"statementId"_s, deviation.statementId},
            {u"sheetId"_s, deviation.sheetId}});
    }
    return result;
}

bool ConflictModel::load()
{
    const auto deviations = m_repository.all();
    m_deviations = deviations.value_or(QList<Deviation>());
    m_errorMessage = deviations ? QString() : m_repository.errorString();
    emit changed();
    return deviations.has_value();
}

bool ConflictModel::setCleared(int key, bool cleared)
{
    if (key < 0 || key >= m_deviations.size())
        return false;
    if (!m_repository.setCleared(m_deviations.at(key), cleared)) {
        m_errorMessage = m_repository.errorString();
        emit changed();
        return false;
    }
    return load();
}
