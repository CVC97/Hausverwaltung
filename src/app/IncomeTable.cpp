#include "IncomeTable.h"

#include "Format.h"
#include "PdfTable.h"

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace {

using PdfTable::thick;
using PdfTable::thin;

// Spalten der Tabelle in Millimetern, zusammen so breit wie das Blatt.
struct Column
{
    double width;
    Qt::Alignment alignment;
    const char16_t *title;
};

const std::array<Column, 10> columns{{
    {11, Qt::AlignRight, u"Nr."},
    {41, Qt::AlignLeft, u"Wohnung"},
    {55, Qt::AlignLeft, u"Nutzer"},
    {19, Qt::AlignRight, u"m²"},
    {24, Qt::AlignRight, u"Miete €"},
    {22, Qt::AlignRight, u"Garage €"},
    {27, Qt::AlignRight, u"Nebenkosten €"},
    {25, Qt::AlignRight, u"Miete+NK €"},
    {27, Qt::AlignRight, u"Gesamtmiete €"},
    {16, Qt::AlignRight, u"€/m²"},
}};

using Cells = std::array<QString, columns.size()>;

QString moneyText(const std::optional<qint64> &cents)
{
    return cents ? Format::money(*cents) : QString();
}

Cells cellsOf(const Income::Line &line)
{
    Cells cells;
    cells[0] = QString::number(line.apartment.number);
    cells[1] = line.apartment.name;
    cells[3] = line.apartment.areaCenti ? Format::area(*line.apartment.areaCenti) : QString();
    if (!line.tenancy) {
        cells[2] = u"nicht vermietet"_s;
        return cells;
    }
    const Payment &payment = line.payment;
    cells[2] = line.tenancy->tenant + (line.nextText().isEmpty() ? QString() : u" *"_s);
    cells[4] = moneyText(payment.rentCents);
    cells[5] = moneyText(payment.garageCents);
    cells[6] = moneyText(payment.ancillaryCents);
    if (!payment.isEmpty()) {
        cells[7] = Format::money(payment.totalCents() - payment.garageCents.value_or(0));
        cells[8] = Format::money(payment.totalCents());
    }
    cells[9] = moneyText(line.centsPerSquareMeter());
    return cells;
}

Cells cellsOf(const QString &title, const Income::Sum &sum)
{
    return {QString(), title, {}, {}, Format::money(sum.rentCents), Format::money(sum.garageCents),
            Format::money(sum.ancillaryCents), Format::money(sum.rentCents + sum.ancillaryCents),
            Format::money(sum.totalCents()), {}};
}

class Table
{
public:
    explicit Table(PdfPage &page) : m_page(page) {}

    void draw(const Income::Result &result)
    {
        drawHead();
        for (const Income::Line &line : result.lines)
            drawRow(cellsOf(line), false);
        m_page.horizontal(left, right, m_page.y, thick);

        // Die Summen bleiben zusammen.
        if (m_page.ensure(30))
            drawHead();
        Cells month = cellsOf(u"Summe im Monat"_s, result.monthSum);
        month[3] = Format::area(result.areaCenti);
        drawRow(month, true);
        drawRow(cellsOf(u"Ganzes Jahr %1"_s.arg(result.month.year()), result.yearSum), true);
        m_page.horizontal(left, right, m_page.y, thick);

        const auto total = [this](const QString &label, const Income::Sum &sum, bool strong) {
            m_page.setFont(10, strong);
            const double top = m_page.y;
            m_page.cell(left, top, 107, 6, label, Qt::AlignLeft);
            m_page.cell(left + 107, top, 43, 6, euro(sum.rentCents + sum.garageCents),
                        Qt::AlignRight);
            m_page.y = top + 6;
        };
        m_page.y += 3;
        total(u"Miete und Garage im Monat"_s, result.monthSum, false);
        total(u"Miete und Garage im ganzen Jahr %1"_s.arg(result.month.year()), result.yearSum,
              true);
        m_page.horizontal(left + 120, left + 150, m_page.y, thin);
        m_page.horizontal(left + 120, left + 150, m_page.y + 0.8, thin);
        m_page.y += 5;
        drawChanges(result);
    }

private:
    static constexpr double left = PdfTable::edges.left;
    static constexpr double right = PdfTable::edges.right;

    static QString euro(qint64 cents) { return Format::money(cents) + u" €"_s; }

    void drawColumns(double top, double height)
    {
        double x = left;
        for (const Column &column : columns) {
            m_page.vertical(x, top, height, x == left ? thick : thin);
            x += column.width;
        }
        m_page.vertical(right, top, height, thick);
    }

    void drawHead()
    {
        const double top = m_page.y;
        constexpr double height = 8;
        m_page.setFont(8.5, true);
        m_page.horizontal(left, right, top, thick);
        drawColumns(top, height);
        double x = left;
        for (const Column &column : columns) {
            m_page.cell(x, top, column.width, height, QString::fromUtf16(column.title),
                        column.alignment);
            x += column.width;
        }
        m_page.y = top + height;
        m_page.horizontal(left, right, m_page.y, thick);
    }

    void drawRow(const Cells &cells, bool strong)
    {
        double height = 5;
        for (size_t i = 0; i < columns.size(); ++i) {
            m_page.setFont(9, strong || i == 1 || i == 8);
            height = std::max(height, m_page.height(columns[i].width - 3, cells[i]));
        }
        height += 1.6;
        if (m_page.ensure(height + 1))
            drawHead();
        const double top = m_page.y;
        drawColumns(top, height);
        double x = left;
        for (size_t i = 0; i < columns.size(); ++i) {
            m_page.setFont(9, strong || i == 1 || i == 8);
            m_page.cell(x, top, columns[i].width, height, cells[i], columns[i].alignment);
            x += columns[i].width;
        }
        m_page.y = top + height;
        m_page.horizontal(left, right, m_page.y, thin);
    }

    // Erklärung der Sterne, z. B. für kommende Mieterhöhungen.
    void drawChanges(const Income::Result &result)
    {
        m_page.setFont(9);
        for (const Income::Line &line : result.lines) {
            const QString text = line.nextText();
            if (text.isEmpty())
                continue;
            m_page.ensure(6);
            m_page.paragraph(u"* %1, %2"_s.arg(line.tenancy->tenant, text), 0.6);
        }
    }

    PdfPage &m_page;
};

} // namespace

QString IncomeTable::fileName() const
{
    return pdfFileName(u"Einnahmen %1 - %2 - %3"_s.arg(result.month.toString(u"yyyy-MM"_s),
                                                        house.name, date.toString(Qt::ISODate)));
}

bool IncomeTable::writePdf(QIODevice *device) const
{
    return PdfTable::write(device, u"Einnahmen "_s + Format::monthName(result.month), house, date,
                           [this](PdfPage &page) { Table(page).draw(result); });
}
