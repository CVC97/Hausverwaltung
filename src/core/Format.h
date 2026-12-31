#pragma once

#include <QDate>
#include <QString>

#include <optional>

// Umwandlung zwischen Benutzereingaben in deutscher Schreibweise und gespeicherten Werten.
namespace Format {

// Entfernt Leerzeichen am Rand. Nie null, weil SQLite das als NULL speichern würde.
QString cleaned(const QString &text);

// „01.04.2024“ oder „1.4.2024“; das Jahr muss vierstellig sein.
std::optional<QDate> parseDate(const QString &text);
QString date(const QDate &date);

// „11.2026“ oder „1.2026“ ergibt den Monatsersten.
std::optional<QDate> parseMonth(const QString &text);
QString month(const QDate &day); // „11.2026“
QString monthName(const QDate &day); // „November 2026“

// „72,5“, „72.50“ oder „72,5 m²“ ergibt 7250 Hundertstel-Quadratmeter.
std::optional<int> parseArea(const QString &text);
QString area(int centi); // „72,50“

// „1.234,56“, „1234.5“ oder „1234 €“ ergibt Cent.
std::optional<qint64> parseMoney(const QString &text);
QString money(qint64 cents); // „1.234,56“
QString shortMoney(qint64 cents); // volle Euro ohne Cent: „1.234“, sonst wie money

// „8,5“ oder „412 m³“ ergibt Tausendstel-Kubikmeter. Ein Punkt wird abgelehnt, weil „1.234“
// sowohl 1234 als auch 1,234 heißen könnte.
std::optional<qint64> parseVolume(const QString &text);
QString volume(qint64 milli); // „8,5“

QString number(qint64 value); // „4.015“

// Prüft die Prüfziffer. Ergebnis ohne Leerzeichen und in Großbuchstaben.
std::optional<QString> parseIban(const QString &text);
QString iban(const QString &iban); // in Vierergruppen

// Vergleich für Listen: ohne Groß-/Kleinschreibung, „Wohnung 2“ vor „Wohnung 10“.
bool naturalLess(const QString &a, const QString &b);

} // namespace Format
