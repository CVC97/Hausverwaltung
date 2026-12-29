#include "NavigationModel.h"

#include <algorithm>

NavigationModel::NavigationModel(Database &database, QObject *parent)
    : QAbstractListModel(parent)
    , m_houses(database)
    , m_apartments(database)
{
}

int NavigationModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant NavigationModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid))
        return {};
    const Row &row = m_rows.at(index.row());
    switch (role) {
    case HouseIdRole:
        return row.houseId;
    case ApartmentIdRole:
        return row.apartmentId;
    case TitleRole:
        return row.title;
    case NumberRole:
        return row.number;
    case ExpandableRole:
        return row.expandable;
    case ExpandedRole:
        return row.expanded;
    }
    return {};
}

QHash<int, QByteArray> NavigationModel::roleNames() const
{
    return {{HouseIdRole, "houseId"},
            {ApartmentIdRole, "apartmentId"},
            {TitleRole, "title"},
            {NumberRole, "number"},
            {ExpandableRole, "expandable"},
            {ExpandedRole, "expanded"}};
}

bool NavigationModel::load()
{
    const auto houses = m_houses.all();
    if (!houses)
        return false;
    QList<Row> rows;
    for (const House &house : *houses) {
        const bool expandable = house.apartmentCount > 0;
        const bool expanded = expandable && m_expanded.contains(house.id);
        rows.append({house.id, {}, house.name, expandable, expanded});
        if (!expanded)
            continue;
        const auto apartments = m_apartments.ofHouse(house.id, QDate::currentDate());
        if (!apartments)
            return false;
        for (const Apartment &apartment : *apartments)
            rows.append({house.id, apartment.id, apartment.name, false, false,
                         QString::number(apartment.number)});
    }
    setRows(rows);
    return true;
}

void NavigationModel::expand(const QString &houseId)
{
    m_expanded.insert(houseId);
    load();
}

void NavigationModel::toggle(const QString &houseId)
{
    if (!m_expanded.remove(houseId))
        m_expanded.insert(houseId);
    load();
}

// Ersetzt nur den geänderten Abschnitt, damit Scrollposition und Tastaturfokus erhalten bleiben.
void NavigationModel::setRows(const QList<Row> &rows)
{
    const auto oldSize = m_rows.size();
    const auto newSize = rows.size();
    const auto shorter = std::min(oldSize, newSize);

    qsizetype prefix = 0;
    while (prefix < shorter && m_rows.at(prefix).sameItem(rows.at(prefix)))
        ++prefix;
    qsizetype suffix = 0;
    while (suffix < shorter - prefix
           && m_rows.at(oldSize - 1 - suffix).sameItem(rows.at(newSize - 1 - suffix)))
        ++suffix;

    const int first = static_cast<int>(prefix);
    if (oldSize > prefix + suffix) {
        beginRemoveRows({}, first, static_cast<int>(oldSize - suffix - 1));
        m_rows.remove(prefix, oldSize - suffix - prefix);
        endRemoveRows();
    }
    if (newSize > prefix + suffix) {
        beginInsertRows({}, first, static_cast<int>(newSize - suffix - 1));
        m_rows = rows;
        endInsertRows();
    } else {
        m_rows = rows;
    }
    if (!m_rows.isEmpty())
        emit dataChanged(index(0), index(rowCount() - 1));
}
