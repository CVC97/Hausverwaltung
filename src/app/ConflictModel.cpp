#include "ConflictModel.h"

#include "Format.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

QString detail(const QString &name, const std::optional<qint64> &entered, qint64 agreed)
{
    return u"%1: eingetragen %2 €, vereinbart %3 €"_s
        .arg(name, Format::money(*entered), Format::money(agreed));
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
        QStringList details;
        if (deviation.operatingCents && *deviation.operatingCents != deviation.agreed.operatingCents)
            details << detail(u"Vorauszahlung Betriebskosten"_s, deviation.operatingCents,
                              deviation.agreed.operatingCents);
        if (deviation.heatingCents && *deviation.heatingCents != deviation.agreed.heatingCents)
            details << detail(u"Vorauszahlung Heizkosten"_s, deviation.heatingCents,
                              deviation.agreed.heatingCents);
        result.append(QVariantMap{
            {u"key"_s, static_cast<int>(i)},
            {u"title"_s, u"%1, Abrechnung %2"_s.arg(deviation.tenant).arg(deviation.year)},
            {u"place"_s, deviation.houseName + u", "_s + deviation.apartmentName},
            {u"details"_s, details.join(u'\n')},
            {u"houseId"_s, deviation.houseId},
            {u"apartmentId"_s, deviation.apartmentId},
            {u"tenancyId"_s, deviation.tenancyId},
            {u"statementId"_s, deviation.statementId}});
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
