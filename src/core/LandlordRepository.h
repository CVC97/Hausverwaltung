#pragma once

#include <QString>

#include <optional>

class Database;

// Gestaltung des Briefs mit der Abrechnung.
struct LetterOptions
{
    bool classic = false;     // eine große Tabelle wie im früheren Programm
    bool qrCode = true;       // Überweisung mit der Banking-App
    bool explanation = false; // zusätzliche Seite, die die Verteilung erklärt
    int paymentDays = 14;     // Zahlungsziel ab Briefdatum
};

// Absender aller Abrechnungen. Es gibt genau einen Vermieter für alle Häuser.
struct Landlord
{
    QString name;
    QString street;
    QString postalCode;
    QString city;
    QString phone;
    QString fax;
    QString email;
    QString bank;
    QString iban; // ohne Leerzeichen
    QString bic;
    LetterOptions letter;
};

class LandlordRepository
{
public:
    explicit LandlordRepository(Database &database) : m_database(database) {}

    // Leere Felder, solange nichts eingetragen ist; std::nullopt bei einem Datenbankfehler.
    std::optional<Landlord> load();
    bool save(const Landlord &landlord);

    QString errorString() const { return m_error; }

private:
    Database &m_database;
    QString m_error;
};
