#pragma once

#include "DeviationRepository.h"

#include <QObject>
#include <QVariantList>

// Konflikte im ganzen Programm: von Hand geänderte Werte, die nicht zu den Angaben passen, aus
// denen sie sich sonst ergeben. Geklärte bleiben in der Liste, zählen aber nicht mehr.
class ConflictModel : public QObject
{
    Q_OBJECT
    // Listen von { key, title, place, details, openText, houseId, apartmentId, tenancyId,
    // statementId, sheetId }. sheetId ist gesetzt, wenn es um Wasserstände geht.
    Q_PROPERTY(QVariantList open READ open NOTIFY changed)
    Q_PROPERTY(QVariantList cleared READ cleared NOTIFY changed)
    Q_PROPERTY(int openCount READ openCount NOTIFY changed)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY changed)

public:
    explicit ConflictModel(Database &database, QObject *parent = nullptr);

    QVariantList open() const { return list(false); }
    QVariantList cleared() const { return list(true); }
    int openCount() const;
    QString errorMessage() const { return m_errorMessage; }

    Q_INVOKABLE bool load();
    // key stammt aus der zuletzt geladenen Liste.
    Q_INVOKABLE bool setCleared(int key, bool cleared);

signals:
    void changed();

private:
    QVariantList list(bool cleared) const;

    DeviationRepository m_repository;
    QList<Deviation> m_deviations;
    QString m_errorMessage;
};
