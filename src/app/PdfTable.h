#pragma once

#include "HouseRepository.h"
#include "PdfPage.h"

#include <QDate>

#include <functional>

class QIODevice;

// Gemeinsames Blatt für die Listen eines Hauses: A4 quer mit Überschrift und Anschrift.
namespace PdfTable {

constexpr PdfPage::Edges edges{15, 282, 197};
constexpr double thin = 0.15; // Linien in Millimetern
constexpr double thick = 0.45;

// draw zeichnet ab page.y die Tabelle.
bool write(QIODevice *device, const QString &title, const House &house, const QDate &date,
           const std::function<void(PdfPage &)> &draw);

} // namespace PdfTable
