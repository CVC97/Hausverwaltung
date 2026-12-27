#pragma once

#include "HouseRepository.h"
#include "LandlordRepository.h"
#include "ListModel.h"
#include "StatementModels.h"

#include <QUrl>
#include <QVariantMap>

// Angaben zum Vermieter. Von ListModel wird nur die Fehlermeldung für das Formular gebraucht.
class LandlordModel : public ListModel
{
    Q_OBJECT

public:
    explicit LandlordModel(Database &database, QObject *parent = nullptr);

    // Es gibt nur einen Vermieter, die ID spielt deshalb keine Rolle.
    Q_INVOKABLE QVariantMap values(const QString &id);
    Q_INVOKABLE QString save(const QVariantMap &values);

    // Brief mit erfundenem Mieter und den noch nicht gespeicherten Angaben des Formulars.
    // Ergebnis: Adresse der Datei zum Öffnen, leer bei einem Fehler.
    Q_INVOKABLE QUrl preview(const QVariantMap &values);

private:
    std::optional<Landlord> parse(const QVariantMap &values);

    LandlordRepository m_repository;
};

// Speichert die geöffnete Abrechnung eines Mieters als PDF.
class LetterExporter : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString savedPath READ savedPath NOTIFY changed) // leer, wenn nichts gespeichert ist
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY changed)

public:
    LetterExporter(Database &database, const BillingModel &billing, const QString &folder,
                   QObject *parent = nullptr);

    QString savedPath() const { return m_savedPath; }
    QString errorMessage() const { return m_errorMessage; }

    // Ergebnis: Adresse der Datei zum Öffnen, leer bei einem Fehler.
    Q_INVOKABLE QUrl save(const QString &tenancyId);
    Q_INVOKABLE void reset() { finish({}, {}); }

signals:
    void changed();

private:
    void finish(const QString &path, const QString &error);

    LandlordRepository m_landlord;
    HouseRepository m_houses;
    const BillingModel &m_billing;
    QString m_folder;
    QString m_savedPath;
    QString m_errorMessage;
};
