#include "Letter.h"

#include "Format.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QPdfWriter>
#include <QRegularExpression>

#include <algorithm>
#include <array>
#include <cstdlib>

using namespace Qt::StringLiterals;

namespace {

QString euro(qint64 cents)
{
    return Format::money(cents) + u" €"_s;
}

QStringList withoutEmpty(QStringList lines)
{
    lines.removeAll(QString());
    return lines;
}

QString town(const QString &postalCode, const QString &city)
{
    return u"%1 %2"_s.arg(postalCode, city).trimmed();
}

// „Karl von der Heide“ ergibt „von der Heide“, „Anna Maria Muster“ ergibt „Muster“.
// Leer, wenn der Name mehrere Personen nennt.
QString surname(const QString &name)
{
    const QStringList words = name.split(u' ', Qt::SkipEmptyParts);
    if (words.isEmpty() || name.contains(u'&') || name.contains(u',') || name.contains(u'/')
        || words.contains(u"und"_s) || words.contains(u"u."_s))
        return {};
    for (qsizetype i = 1; i < words.size() - 1; ++i) {
        if (words.at(i).at(0).isLower())
            return words.mid(i).join(u' ');
    }
    return words.constLast();
}

// Spalten der Tabelle in Millimetern.
struct Column
{
    double x;
    double width;
    Qt::Alignment alignment;
    const char16_t *title;
};

constexpr double leftEdge = 20;
constexpr double rightEdge = 195;
constexpr double bottomEdge = 280;

const std::array<Column, 8> columns{{
    {20, 36, Qt::AlignLeft, u"Abrechnungsposten"},
    {57, 27, Qt::AlignLeft, u"Verteilt nach"},
    {84, 17, Qt::AlignRight, u"Gesamt"},
    {102, 17, Qt::AlignRight, u"Ihr Anteil"},
    {121, 10, Qt::AlignLeft, u"Einh."},
    {131, 25, Qt::AlignLeft, u"Berechnung"},
    {156, 20, Qt::AlignRight, u"Gesamt"},
    {176, 19, Qt::AlignRight, u"Ihr Anteil"},
}};

std::array<QString, 8> cells(const Billing::Line &line, const Billing::Share &share, int allDays)
{
    QString total;
    QString part;
    QString unit;
    QString how;
    const QString days = u"× %1/%2 Tage"_s.arg(share.days).arg(allDays);
    switch (line.cost.key) {
    case CostKey::Unit:
        total = Format::number(line.total);
        part = Format::number(line.share);
        unit = u"Whg."_s;
        how = days;
        break;
    case CostKey::Area:
        total = Format::area(static_cast<int>(line.total));
        part = Format::area(static_cast<int>(line.share));
        unit = u"m²"_s;
        how = days;
        break;
    case CostKey::Persons: {
        total = Format::number(line.total);
        part = Format::number(line.share);
        unit = u"P × T"_s;
        QStringList spans;
        for (const Billing::PersonSpan &span : share.spans)
            spans << u"%1 × %2"_s.arg(span.persons).arg(span.days);
        how = spans.join(u" + "_s);
        break;
    }
    case CostKey::Water:
        total = Format::volume(line.total);
        part = Format::volume(line.share);
        unit = u"m³"_s;
        how = u"Zähler"_s;
        break;
    case CostKey::Heating:
        total = Format::money(line.total);
        part = Format::money(line.share);
        unit = u"€"_s;
        how = u"Festbetrag"_s;
        break;
    }
    return {line.cost.name, Billing::keyText(line.cost.key), total, part, unit, how,
            euro(*line.cost.amountCents), euro(line.amountCents)};
}

// Zeichnet von oben nach unten; alle Maße in Millimetern ab Blattrand.
class Page
{
public:
    Page(QPdfWriter &writer, QPainter &painter)
        : m_writer(writer), m_painter(painter), m_scale(writer.resolution() / 25.4)
    {
    }

    double y = 0;

    void setFont(double points, bool bold = false)
    {
        QFont font(u"Inter"_s);
        font.setPointSizeF(points);
        // Ersatzzeichen der Schrift kommen beim Kopieren aus dem PDF falsch an: Mit „calt“
        // fehlen „-“ und „×“, mit „tnum“ alle Ziffern, also auch die der IBAN.
        font.setFeature("calt", 0);
        font.setWeight(bold ? QFont::DemiBold : QFont::Normal);
        m_painter.setFont(font);
    }

    double height(double width, const QString &text) const
    {
        const QRectF area(0, 0, width * m_scale, 1000 * m_scale);
        return m_painter.boundingRect(area, Qt::TextWordWrap, text).height() / m_scale;
    }

    void text(double x, double width, const QString &text, Qt::Alignment alignment = Qt::AlignLeft)
    {
        const QRectF area(x * m_scale, y * m_scale, width * m_scale, 1000 * m_scale);
        m_painter.drawText(area, static_cast<int>(alignment | Qt::AlignTop) | Qt::TextWordWrap,
                           text);
    }

    // Text über die ganze Breite, danach geht es darunter weiter.
    void paragraph(const QString &content, double gap, Qt::Alignment alignment = Qt::AlignLeft)
    {
        text(leftEdge, rightEdge - leftEdge, content, alignment);
        y += height(rightEdge - leftEdge, content) + gap;
    }

    void line(double from, double to, double thickness = 0.2)
    {
        m_painter.setPen(QPen(Qt::black, thickness * m_scale));
        m_painter.drawLine(QPointF(from * m_scale, y * m_scale), QPointF(to * m_scale, y * m_scale));
    }

    // Beginnt eine neue Seite, wenn der nächste Block nicht mehr passt.
    bool ensure(double needed)
    {
        if (y + needed <= bottomEdge)
            return false;
        m_writer.newPage();
        ++m_number;
        const QFont font = m_painter.font();
        y = 15;
        setFont(8.5);
        text(leftEdge, rightEdge - leftEdge, u"Seite %1"_s.arg(m_number), Qt::AlignRight);
        m_painter.setFont(font);
        y = 25;
        return true;
    }

private:
    QPdfWriter &m_writer;
    QPainter &m_painter;
    double m_scale;
    int m_number = 1;
};

void drawTableHead(Page &page)
{
    page.setFont(8, true);
    page.text(columns[2].x, 72, u"Umlageschlüssel"_s, Qt::AlignHCenter);
    page.text(columns[6].x, rightEdge - columns[6].x, u"Kosten"_s, Qt::AlignHCenter);
    page.y += 4.5;
    for (const Column &column : columns)
        page.text(column.x, column.width, QString::fromUtf16(column.title), column.alignment);
    page.y += 5;
    page.line(leftEdge, rightEdge);
    page.y += 1.5;
    page.setFont(8);
}

} // namespace

QString Letter::problem() const
{
    const auto balance = share.balanceCents();
    if (!balance)
        return u"Die Abrechnung ist noch unvollständig."_s;
    if (landlord.name.isEmpty() || landlord.street.isEmpty() || landlord.city.isEmpty())
        return u"Bitte zuerst Name und Anschrift des Vermieters eintragen. Das geht oben rechts "
               "über den Briefumschlag."_s;
    if (*balance > 0 && landlord.iban.isEmpty())
        return u"Für die Nachzahlung fehlt die IBAN des Vermieters. Sie lässt sich oben rechts "
               "über den Briefumschlag eintragen."_s;
    if (share.tenancy.street.isEmpty() && (house.street.isEmpty() || house.city.isEmpty()))
        return u"Die Anschrift des Mieters fehlt. Bitte Straße und Ort beim Haus eintragen oder "
               "eine eigene Postanschrift beim Mieter."_s;
    return {};
}

QString Letter::greeting() const
{
    const QString salutation = share.tenancy.salutation;
    const QString name = surname(share.tenancy.tenant);
    if (salutation.isEmpty() || name.isEmpty())
        return u"Sehr geehrte Damen und Herren,"_s;
    return u"Sehr %1 %2 %3,"_s.arg(salutation == u"Herr"_s ? u"geehrter"_s : u"geehrte"_s,
                                   salutation, name);
}

QString Letter::fileName() const
{
    static const QRegularExpression forbidden(u"[\\\\/:*?\"<>|\\x00-\\x1f]"_s);
    QString name = u"Abrechnung %1 - %2 - %3 - %4"_s
                       .arg(QString::number(result.from.year()), share.apartmentName,
                            share.tenancy.tenant, date.toString(Qt::ISODate));
    return name.replace(forbidden, u"_"_s) + u".pdf"_s;
}

bool Letter::writePdf(QIODevice *device) const
{
    QPdfWriter writer(device);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageMargins({0, 0, 0, 0});
    writer.setResolution(1200);
    writer.setTitle(u"Betriebskostenabrechnung %1"_s.arg(result.from.year()));
    writer.setAuthor(landlord.name);
    QPainter painter;
    if (!painter.begin(&writer))
        return false;
    Page page(writer, painter);
    constexpr double width = rightEdge - leftEdge;

    // Briefkopf
    page.y = 12;
    page.setFont(9);
    const QString address = withoutEmpty({landlord.street, town(landlord.postalCode, landlord.city)})
                                .join(u", "_s);
    const QString phone = withoutEmpty(
        {landlord.phone.isEmpty() ? QString() : u"Tel. "_s + landlord.phone,
         landlord.fax.isEmpty() ? QString() : u"Fax "_s + landlord.fax}).join(u", "_s);
    const QString email = landlord.email.isEmpty() ? QString() : u"E-Mail: "_s + landlord.email;
    for (const QString &line : withoutEmpty({landlord.name, address, phone, email}))
        page.paragraph(line, 0.4, Qt::AlignHCenter);

    // Anschrift: im Sichtfenster eines Briefumschlags (DIN 5008, Form A)
    page.y = 45;
    page.setFont(10);
    const Tenancy &tenancy = share.tenancy;
    const bool ownAddress = !tenancy.street.isEmpty();
    page.text(leftEdge, width, u"%1, den %2"_s.arg(landlord.city, Format::date(date)),
              Qt::AlignRight);
    for (const QString &line : withoutEmpty(
             {tenancy.salutation, tenancy.tenant, ownAddress ? tenancy.street : house.street,
              ownAddress ? tenancy.town : town(house.postalCode, house.city)})) {
        page.text(leftEdge, 85, line);
        page.y += page.height(85, line) + 0.3;
    }

    // Betreff und Anschreiben
    page.y = std::max(page.y + 8, 76.0);
    page.setFont(10, true);
    const QString place = withoutEmpty({house.street, town(house.postalCode, house.city)})
                              .join(u", "_s);
    page.paragraph(withoutEmpty({house.name == house.street ? QString() : house.name, place,
                                 share.apartmentName}).join(u"  ·  "_s), 4);
    page.setFont(10);
    page.paragraph(greeting(), 2);
    page.paragraph(u"anbei übersenden wir Ihnen die Betriebskostenabrechnung für den "
                   "untenstehenden Zeitraum. Die dieser Abrechnung zugrunde liegenden Belege "
                   "können innerhalb der nächsten 4 Wochen beim Verwalter eingesehen werden."_s, 5);

    // Zeiträume
    const bool heating = std::any_of(share.lines.begin(), share.lines.end(),
                                     [](const Billing::Line &line) {
                                         return line.cost.key == CostKey::Heating;
                                     });
    page.setFont(10, true);
    page.paragraph(heating ? u"Betriebskostenabrechnung mit Heizkosten"_s
                           : u"Betriebskostenabrechnung"_s, 1.5);
    page.setFont(9);
    const auto period = [&page](const QString &label, const QDate &from, const QDate &to, int days) {
        page.text(leftEdge, 50, label);
        page.text(70, 60, u"%1 bis %2"_s.arg(Format::date(from), Format::date(to)));
        page.text(120, 25, u"%1 Tage"_s.arg(days), Qt::AlignRight);
        page.y += 5;
    };
    period(u"Abrechnungszeitraum"_s, result.from, result.to, result.days);
    period(u"Ihr Abrechnungszeitraum"_s, share.from, share.to, share.days);
    page.y += 3;

    // Tabelle
    drawTableHead(page);
    for (const Billing::Line &line : share.lines) {
        const auto texts = cells(line, share, result.days);
        double height = 0;
        for (size_t i = 0; i < columns.size(); ++i)
            height = std::max(height, page.height(columns[i].width, texts[i]));
        if (page.ensure(height + 2))
            drawTableHead(page);
        for (size_t i = 0; i < columns.size(); ++i)
            page.text(columns[i].x, columns[i].width, texts[i], columns[i].alignment);
        page.y += height + 1.2;
    }

    // Ergebnis: bleibt samt Zahlungshinweis zusammen auf einer Seite.
    const qint64 balance = share.balanceCents().value_or(0);
    page.setFont(9);
    page.ensure(balance > 0 ? 62 : 45);
    page.y += 1;
    page.line(leftEdge, rightEdge);
    page.y += 2.5;
    const auto sum = [&page](const QString &label, const QString &amount, bool bold) {
        page.setFont(9, bold);
        page.text(leftEdge, 140, label, Qt::AlignRight);
        page.text(162, rightEdge - 162, amount, Qt::AlignRight);
        page.y += 5;
    };
    sum(u"Ihr Anteil für den Abrechnungszeitraum:"_s, euro(share.sumCents), true);
    page.y += 1;
    sum(u"Ihre Betriebskosten-Vorauszahlungen für den Abrechnungszeitraum:"_s,
        euro(share.operatingPrepaidCents.value_or(0)), false);
    sum(u"Ihre Heizkosten-Vorauszahlungen für den Abrechnungszeitraum:"_s,
        euro(share.heatingPrepaidCents.value_or(0)), false);
    page.y += 1;
    page.line(110, rightEdge);
    page.y += 2;
    sum(balance < 0 ? u"Ihr Guthaben:"_s : u"Ihre Nachzahlung:"_s, euro(std::abs(balance)), true);
    page.line(110, rightEdge, 0.4);
    page.y += 8;

    page.setFont(10);
    if (balance > 0) {
        page.paragraph(u"Bitte überweisen Sie die Nachzahlung auf folgendes Konto:"_s, 2);
        const std::pair<QString, QString> account[]{{u"Kontoinhaber"_s, landlord.name},
                                                    {u"Bank"_s, landlord.bank},
                                                    {u"IBAN"_s, Format::iban(landlord.iban)},
                                                    {u"BIC"_s, landlord.bic}};
        for (const auto &[label, value] : account) {
            if (value.isEmpty())
                continue;
            page.text(leftEdge, 30, label);
            page.text(50, 140, value);
            page.y += 5;
        }
    } else if (balance < 0) {
        page.paragraph(u"Ihr Guthaben wird auf Ihr Konto überwiesen."_s, 0);
    }
    return painter.end();
}
