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
    }
    return {};
}

QHash<int, QByteArray> ListModel::roleNames() const
{
    return {{ItemIdRole, "itemId"},
            {TitleRole, "title"},
            {SubtitleRole, "subtitle"},
            {DetailRole, "detail"}};
}

void ListModel::setRows(const QList<Row> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
    emit countChanged();
}

void ListModel::setError(const QString &message)
{
    if (m_errorMessage == message)
        return;
    m_errorMessage = message;
    emit errorMessageChanged();
}
