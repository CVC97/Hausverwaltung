#include "WaterTable.h"

#include "Format.h"
#include "PdfTable.h"

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace {

constexpr double leftEdge = PdfTable::edges.left;
constexpr double thin = PdfTable::thin;
constexpr double thick = PdfTable::thick;

QString volumeText(const std::optional<qint64> &milli)
{
    return milli ? Format::volume(*milli) : QString();
}

// Name und, wenn er nicht das ganze Jahr hier war, sein Zeitraum.
QString tenantText(const Water::Share &share, int year)
{
    QString text = share.tenancy.tenant;
    if (share.from > QDate(year, 1, 1))
        text += u"\nab "_s + Format::date(share.from);
    if (share.to < QDate(year, 12, 31))
        text += u"\nbis "_s + Format::date(share.to);
    return text;
}

// Ein Zähler in der Tabelle, mit Bezeichnung nur, wenn sie nicht schon über der Spalte steht.
struct Cell
{
    const Water::Line *line = nullptr;
    bool named = false;
};

using Row = QList<Cell>; // eine Zelle je Gruppe

// Verteilt die Zähler eines Mieters auf die Spalten, bei Bedarf in mehreren Zeilen.
QList<Row> rowsOf(const Water::Share &share, const QStringList &groups)
{
    QList<Row> rows{Row(groups.size())};
    const auto place = [&](const Water::Line &line, qsizetype from, qsizetype to, bool named) {
        for (qsizetype r = 0;; ++r) {
            if (r == rows.size())
                rows.append(Row(groups.size()));
            for (qsizetype g = from; g < to; ++g) {
                if (!rows[r][g].line) {
                    rows[r][g] = {&line, named};
                    return;
                }
            }
        }
    };
    for (const Water::Line &line : share.lines) {
        const qsizetype group = groups.indexOf(line.name, 0, Qt::CaseInsensitive);
        if (group >= 0)
            place(line, group, group + 1, false);
    }
    for (const Water::Line &line : share.lines) {
        if (!groups.contains(line.name, Qt::CaseInsensitive))
            place(line, 0, groups.size(), true);
    }
    return rows;
}

class Table
{
public:
    Table(PdfPage &page, const WaterTable &data)
        : m_page(page), m_data(data), m_groups(data.groups())
    {
        const bool narrow = m_groups.size() > 2;
        m_apartment = narrow ? 45 : 55;
        m_sum = narrow ? 21 : 26;
        m_group = narrow ? 67 : 93;
        m_number = narrow ? 19 : 27;
    }

    void draw()
    {
        drawHead();
        for (const Water::Share &share : m_data.result.shares)
            drawShare(share);
        drawTotal();
        if (!m_data.result.mainLines.isEmpty())
            drawMain();
    }

private:
    double reading() const { return (m_group - m_number) / 3; }
    double sumX() const { return leftEdge + m_apartment + m_group * m_groups.size(); }
    double right() const { return sumX() + m_sum; }
    double groupX(qsizetype group) const { return leftEdge + m_apartment + m_group * group; }

    // Senkrechte Linien einer Zeile. Dicker, wo eine neue Gruppe beginnt.
    void drawColumns(double top, double height)
    {
        m_page.vertical(leftEdge, top, height, thick);
        for (qsizetype g = 0; g < m_groups.size(); ++g) {
            m_page.vertical(groupX(g), top, height, thick);
            for (int i = 0; i < 3; ++i)
                m_page.vertical(groupX(g) + m_number + i * reading(), top, height, thin);
        }
        m_page.vertical(sumX(), top, height, thick);
        m_page.vertical(right(), top, height, thick);
    }

    void drawHead()
    {
        const double top = m_page.y;
        constexpr double nameHeight = 7;
        constexpr double headHeight = 11;
        m_page.setFont(9.5, true);
        m_page.horizontal(leftEdge, right(), top, thick);
        for (qsizetype g = 0; g < m_groups.size(); ++g)
            m_page.cell(groupX(g), top, m_group, nameHeight, m_groups.at(g), Qt::AlignHCenter);
        if (!m_groups.isEmpty())
            m_page.horizontal(groupX(0), sumX(), top + nameHeight, thin);
        for (qsizetype g = 0; g <= m_groups.size(); ++g)
            m_page.vertical(groupX(g), top, nameHeight, thick);
        m_page.vertical(leftEdge, top, nameHeight, thick);
        m_page.vertical(right(), top, nameHeight, thick);

        const double below = top + nameHeight;
        drawColumns(below, headHeight);
        m_page.setFont(8.5, true);
        m_page.cell(leftEdge, top, m_apartment, nameHeight + headHeight, u"Wohnung"_s, Qt::AlignLeft);
        m_page.cell(sumX(), top, m_sum, nameHeight + headHeight, u"Gesamt\nm³"_s, Qt::AlignRight);
        for (qsizetype g = 0; g < m_groups.size(); ++g) {
            const double x = groupX(g);
            m_page.cell(x, below, m_number, headHeight, u"Zähler-Nr."_s, Qt::AlignLeft);
            const std::array titles{u"Stand\n%1"_s.arg(m_data.year),
                                    u"Stand\n%1"_s.arg(m_data.year - 1), m_groups.size() > 2 ? u"Verbr.\nm³"_s : u"Verbrauch\nm³"_s};
            for (size_t i = 0; i < titles.size(); ++i)
                m_page.cell(x + m_number + double(i) * reading(), below, reading(), headHeight, titles[i],
                     Qt::AlignRight);
        }
        m_page.y = below + headHeight;
        m_page.horizontal(leftEdge, right(), m_page.y, thick);
    }

    static QString numberText(const Cell &cell)
    {
        if (!cell.named)
            return cell.line->number;
        return cell.line->number.isEmpty() ? cell.line->name
                                           : cell.line->name + u'\n' + cell.line->number;
    }

    void drawShare(const Water::Share &share)
    {
        const QList<Row> rows = rowsOf(share, m_groups);
        const QString tenant = tenantText(share, m_data.year);

        // Höhe: so viel wie nötig, mindestens aber zwei Textzeilen.
        m_page.setFont(9.5, true);
        const double nameHeight = m_page.height(m_apartment - 3, share.apartmentName);
        m_page.setFont(9);
        const double leftHeight = nameHeight + m_page.height(m_apartment - 3, tenant) + 1.6;
        QList<double> heights;
        double height = 0;
        for (const Row &row : rows) {
            double needed = 5;
            for (const Cell &c : row) {
                if (c.line)
                    needed = std::max(needed, m_page.height(m_number - 3, numberText(c)));
            }
            heights.append(needed + 1.6);
            height += heights.constLast();
        }
        if (height < leftHeight) { // den Rest gleichmäßig verteilen
            for (double &h : heights)
                h += (leftHeight - height) / double(heights.size());
            height = leftHeight;
        }

        if (m_page.ensure(height + 1))
            drawHead();
        const double top = m_page.y;
        drawColumns(top, height);
        m_page.setFont(9.5, true);
        m_page.y = top + 0.8;
        m_page.text(leftEdge + 1.5, m_apartment - 3, share.apartmentName);
        m_page.setFont(9);
        m_page.y = top + 0.8 + nameHeight;
        m_page.text(leftEdge + 1.5, m_apartment - 3, tenant);

        double y = top;
        for (qsizetype r = 0; r < rows.size(); ++r) {
            const double rowHeight = heights.at(r);
            if (r > 0)
                m_page.horizontal(groupX(0), sumX(), y, thin);
            m_page.setFont(9);
            for (qsizetype g = 0; g < m_groups.size(); ++g) {
                const Cell &c = rows.at(r).at(g);
                if (!c.line)
                    continue;
                const double x = groupX(g);
                m_page.cell(x, y, m_number, rowHeight, numberText(c), Qt::AlignLeft);
                const std::array values{volumeText(c.line->endMilli), volumeText(c.line->startMilli),
                                        c.line->tooLow() ? u"prüfen"_s
                                                         : volumeText(c.line->consumption())};
                for (size_t i = 0; i < values.size(); ++i)
                    m_page.cell(x + m_number + double(i) * reading(), y, reading(), rowHeight, values[i],
                         Qt::AlignRight);
            }
            y += rowHeight;
        }
        m_page.setFont(9.5, true);
        m_page.cell(sumX(), top, m_sum, height, volumeText(share.sumMilli), Qt::AlignRight);
        m_page.y = top + height;
        m_page.horizontal(leftEdge, right(), m_page.y, thin);
    }

    void drawTotal()
    {
        const bool complete = std::all_of(m_data.result.shares.begin(), m_data.result.shares.end(),
                                          [](const Water::Share &share) { return share.sumMilli; });
        if (m_page.ensure(12))
            m_page.y += 2;
        const double top = m_page.y;
        m_page.horizontal(leftEdge, right(), top, thick);
        m_page.setFont(10, true);
        m_page.cell(leftEdge, top + 1, sumX() - leftEdge, 8,
             u"Gesamtsumme "_s + m_data.house.name
                 + (complete ? QString() : u" (noch unvollständig)"_s),
             Qt::AlignLeft);
        if (complete) {
            m_page.cell(sumX() - 10, top + 1, m_sum + 10, 8, Format::volume(m_data.result.totalMilli),
                 Qt::AlignRight);
            // Doppelt unterstrichen, wie in der Vorlage.
            m_page.horizontal(sumX(), right(), top + 9, thin);
            m_page.horizontal(sumX(), right(), top + 9.8, thin);
        }
        m_page.y = top + 11;
    }

    // Die Hauptwasseruhr als eigene kleine Tabelle, darunter der Vergleich.
    void drawMain()
    {
        const Water::Result &result = m_data.result;
        constexpr std::array widths{60.0, 35.0, 28.0, 28.0, 28.0};
        constexpr double rowHeight = 7;
        constexpr double headHeight = 11;
        double end = leftEdge;
        for (const double width : widths)
            end += width;
        const auto row = [&](const std::array<QString, 5> &texts, double height) {
            const double top = m_page.y;
            double x = leftEdge;
            m_page.vertical(x, top, height, thick);
            for (size_t i = 0; i < widths.size(); ++i) {
                m_page.cell(x, top, widths[i], height, texts[i],
                            i < 2 ? Qt::AlignLeft : Qt::AlignRight);
                x += widths[i];
                m_page.vertical(x, top, height, i + 1 < widths.size() ? thin : thick);
            }
            m_page.y = top + height;
            m_page.horizontal(leftEdge, end, m_page.y, thin);
        };

        m_page.ensure(6 + headHeight + rowHeight * double(result.mainLines.size()) + 8);
        m_page.y += 4;
        m_page.horizontal(leftEdge, end, m_page.y, thick);
        m_page.setFont(8.5, true);
        row({u"Hauptwasseruhr"_s, u"Zähler-Nr."_s, u"Stand\n%1"_s.arg(m_data.year),
             u"Stand\n%1"_s.arg(m_data.year - 1), u"Verbrauch\nm³"_s}, headHeight);
        m_page.setFont(9);
        for (const Water::Line &line : result.mainLines)
            row({line.name, line.number, volumeText(line.endMilli), volumeText(line.startMilli),
                 line.tooLow() ? u"prüfen"_s : volumeText(line.consumption())}, rowHeight);
        if (result.mainMilli) {
            m_page.y += 2;
            m_page.setFont(9.5, true);
            m_page.paragraph(WaterTable::assignedText(result) + u" · "_s
                                 + WaterTable::restText(result), 0);
        }
    }

    PdfPage &m_page;
    const WaterTable &m_data;
    QStringList m_groups;
    double m_apartment;
    double m_sum;
    double m_group;
    double m_number;
};

} // namespace

QStringList WaterTable::groups() const
{
    QStringList names; // in der Reihenfolge, in der sie zuerst vorkommen
    QList<qsizetype> counts;
    qsizetype metered = 0; // Mieter mit Zählern
    for (const Water::Share &share : result.shares) {
        QStringList seen;
        for (const Water::Line &line : share.lines) {
            if (seen.contains(line.name, Qt::CaseInsensitive))
                continue;
            seen.append(line.name);
            qsizetype index = names.indexOf(line.name, 0, Qt::CaseInsensitive);
            if (index < 0) {
                index = names.size();
                names.append(line.name);
                counts.append(0);
            }
            ++counts[index];
        }
        metered += seen.isEmpty() ? 0 : 1;
    }
    if (names.isEmpty())
        return {};
    // Die häufigsten auswählen, aber in ihrer Reihenfolge lassen.
    QList<qsizetype> order;
    for (qsizetype i = 0; i < names.size(); ++i)
        order.append(i);
    std::stable_sort(order.begin(), order.end(),
                     [&](qsizetype a, qsizetype b) { return counts.at(a) > counts.at(b); });
    QList<qsizetype> chosen{order.constFirst()};
    for (qsizetype i = 1; i < order.size() && chosen.size() < 3; ++i) {
        if (counts.at(order.at(i)) * 2 >= metered)
            chosen.append(order.at(i));
    }
    std::sort(chosen.begin(), chosen.end());
    QStringList groups;
    for (const qsizetype index : std::as_const(chosen))
        groups.append(names.at(index));
    return groups;
}

QString WaterTable::assignedText(const Water::Result &result)
{
    const QString assigned = Format::volume(result.totalMilli);
    return result.mainMilli
        ? u"Wasser zugeordnet: %1 von %2 m³"_s.arg(assigned, Format::volume(*result.mainMilli))
        : u"Wasser zugeordnet: %1 m³"_s.arg(assigned);
}

QString WaterTable::restText(const Water::Result &result)
{
    if (!result.mainMilli) {
        const bool tooLow = std::any_of(result.mainLines.begin(), result.mainLines.end(),
                                        [](const Water::Line &line) { return line.tooLow(); });
        return tooLow ? u"Hauptwasseruhr prüfen"_s : u"Hauptwasseruhr fehlt noch"_s;
    }
    const qint64 rest = *result.mainMilli - result.totalMilli;
    return rest > 0   ? u"%1 m³ nicht zugeordnet"_s.arg(Format::volume(rest))
           : rest < 0 ? u"%1 m³ zu viel"_s.arg(Format::volume(-rest))
                      : u"Alles zugeordnet"_s;
}

QString WaterTable::fileName() const
{
    return pdfFileName(u"Wasserstände %1 - %2 - %3"_s.arg(QString::number(year), house.name,
                                                           date.toString(Qt::ISODate)));
}

bool WaterTable::writePdf(QIODevice *device) const
{
    return PdfTable::write(device, u"Wasserstände %1"_s.arg(year), house, date,
                           [this](PdfPage &page) { Table(page, *this).draw(); });
}
