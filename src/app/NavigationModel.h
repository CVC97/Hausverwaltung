#pragma once

#include "ApartmentRepository.h"
#include "HouseRepository.h"

#include <QAbstractListModel>
#include <QSet>

// Baum für die linke Leiste als flache Liste: jedes Haus, darunter seine Wohnungen,
// sofern das Haus aufgeklappt ist.
class NavigationModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        HouseIdRole = Qt::UserRole + 1,
        ApartmentIdRole, // leer bei einem Haus
        TitleRole,
        NumberRole, // leer bei einem Haus: Neben dem Namen sähe sie wie die Hausnummer aus
        ExpandableRole,
        ExpandedRole,
    };

    explicit NavigationModel(Database &database, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE bool load();
    Q_INVOKABLE void expand(const QString &houseId);
    Q_INVOKABLE void toggle(const QString &houseId);

private:
    struct Row
    {
        QString houseId;
        QString apartmentId;
        QString title;
        bool expandable = false;
        bool expanded = false;
        QString number = {};

        bool sameItem(const Row &other) const
        {
            return houseId == other.houseId && apartmentId == other.apartmentId;
        }
    };

    void setRows(const QList<Row> &rows);

    HouseRepository m_houses;
    ApartmentRepository m_apartments;
    QSet<QString> m_expanded;
    QList<Row> m_rows;
};
