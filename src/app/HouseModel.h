#pragma once

#include "HouseRepository.h"

#include <QAbstractListModel>

// Stellt der Oberfläche die Liste der Häuser bereit.
class HouseModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    enum Role { NameRole = Qt::UserRole + 1, AddressRole };

    explicit HouseModel(Database &database, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return static_cast<int>(m_houses.size()); }
    QString errorMessage() const { return m_errorMessage; }

    bool reload();
    Q_INVOKABLE bool addHouse(const QString &name, const QString &street,
                              const QString &postalCode, const QString &city);
    Q_INVOKABLE void clearError() { setError({}); }

signals:
    void countChanged();
    void errorMessageChanged();

private:
    void setError(const QString &message);

    HouseRepository m_repository;
    QList<House> m_houses;
    QString m_errorMessage;
};
