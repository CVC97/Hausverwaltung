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

// „72,5“, „72.50“ oder „72,5 m²“ ergibt 7250 Hundertstel-Quadratmeter.
std::optional<int> parseArea(const QString &text);
QString area(int centi); // „72,50“

// Vergleich für Listen: ohne Groß-/Kleinschreibung, „Wohnung 2“ vor „Wohnung 10“.
bool naturalLess(const QString &a, const QString &b);

} // namespace Format
