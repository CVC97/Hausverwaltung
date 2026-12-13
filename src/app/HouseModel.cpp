#include "HouseModel.h"

HouseModel::HouseModel(Database &database, QObject *parent)
    : QAbstractListModel(parent)
    , m_repository(database)
{
}

int HouseModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant HouseModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid))
        return {};
    const House &house = m_houses.at(index.row());
    switch (role) {
    case NameRole:
        return house.name;
    case AddressRole: {
        const QString town = QStringLiteral("%1 %2").arg(house.postalCode, house.city).trimmed();
        QStringList parts{house.street, town};
        parts.removeAll(QString());
        return parts.join(QStringLiteral(", "));
    }
    }
    return {};
}

QHash<int, QByteArray> HouseModel::roleNames() const
{
    return {{NameRole, "name"}, {AddressRole, "address"}};
}

bool HouseModel::reload()
{
    const std::optional<QList<House>> houses = m_repository.all();
    if (!houses) {
        setError(m_repository.errorString());
        return false;
    }
    beginResetModel();
    m_houses = *houses;
    endResetModel();
    emit countChanged();
    return true;
}

bool HouseModel::addHouse(const QString &name, const QString &street, const QString &postalCode,
                          const QString &city)
{
    House house{{}, name, street, postalCode, city};
    if (!m_repository.add(house)) {
        setError(m_repository.errorString());
        return false;
    }
    setError({});
    return reload();
}

void HouseModel::setError(const QString &message)
{
    if (m_errorMessage == message)
        return;
    m_errorMessage = message;
    emit errorMessageChanged();
}
