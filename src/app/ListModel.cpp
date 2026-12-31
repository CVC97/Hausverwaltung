#include "ListModel.h"

int ListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant ListModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid))
        return {};
    const Row &row = m_rows.at(index.row());
    switch (role) {
    case ItemIdRole:
        return row.id;
    case TitleRole:
        return row.title;
    case SubtitleRole:
        return row.subtitle;
    case DetailRole:
        return row.detail;
    case NumberRole:
        return row.number;
    case AmountRole:
        return row.amount;
    }
    return {};
}

QHash<int, QByteArray> ListModel::roleNames() const
{
    return {{ItemIdRole, "itemId"},
            {TitleRole, "title"},
            {SubtitleRole, "subtitle"},
            {DetailRole, "detail"},
            {NumberRole, "number"},
            {AmountRole, "amount"}};
}

void ListModel::setRows(const QList<Row> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
    emit countChanged();
}

void ListModel::move(int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= count() || to >= count())
        return;
    // Qt erwartet die Zeile, vor der eingefügt wird.
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    m_rows.move(from, to);
    endMoveRows();
}

void ListModel::setError(const QString &message)
{
    if (m_errorMessage == message)
        return;
    m_errorMessage = message;
    emit errorMessageChanged();
}
