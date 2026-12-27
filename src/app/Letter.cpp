#include "Letter.h"

#include "Format.h"

#include <QPainter>
#include <QPdfWriter>
#include <QRegularExpression>

#include <qrcodegen.hpp>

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

const QColor mutedColor(0x55, 0x55, 0x55);
const QColor boxColor(0xee, 0xee, 0xee);

constexpr double leftEdge = 20;
constexpr double rightEdge = 195;
constexpr double bottomEdge = 286;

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

// Rechenweg in Worten, z. B. „80,00 von 600,00 m² × 59/365 Tage“.
QString basis(const Billing::Line &line, const Billing::Share &share, int allDays)
{
    const QString days = share.days == allDays
        ? QString()
        : u" × %1/%2 Tage"_s.arg(share.days).arg(allDays);
    switch (line.cost.key) {
    case CostKey::Unit:
        return u"%1 von %2 Wohnungen"_s.arg(line.share).arg(line.total) + days;
    case CostKey::Area:
        return u"%1 von %2 m²"_s.arg(Format::area(static_cast<int>(line.share)),
                                     Format::area(static_cast<int>(line.total))) + days;
    case CostKey::Persons: {
        QStringList spans;
        for (const Billing::PersonSpan &span : share.spans)
            spans << u"%1 × %2"_s.arg(span.persons).arg(span.days);
        return u"%1 von %2 Personentagen (%3)"_s.arg(
            Format::number(line.share), Format::number(line.total), spans.join(u" + "_s));
    }
    case CostKey::Water:
        return u"%1 von %2 m³"_s.arg(Format::volume(line.share), Format::volume(line.total));
    case CostKey::Heating:
        return u"laut Einzelabrechnung des Messdienstes"_s;
    }
    Q_UNREACHABLE_RETURN({});
}

QString explanationText(CostKey key)
{
    switch (key) {
    case CostKey::Unit:
        return u"Die Kosten werden gleichmäßig auf alle Wohnungen des Hauses verteilt."_s;
    case CostKey::Area:
        return u"Die Kosten werden nach Quadratmetern verteilt. Maßgeblich ist der Anteil Ihrer "
               "Wohnung an der Wohnfläche des ganzen Hauses."_s;
    case CostKey::Persons:
        return u"Für jeden Tag zählt, wie viele Personen in einer Wohnung leben. Zwei Personen "
               "in 100 Tagen ergeben 200 Personentage. Ihr Anteil sind Ihre Personentage im "
               "Verhältnis zu denen aller Mieter."_s;
    case CostKey::Water:
        return u"Maßgeblich ist der Verbrauch laut Wasserzähler. Ihr Anteil ist Ihr Verbrauch im "
               "Verhältnis zum Verbrauch aller Mieter."_s;
    case CostKey::Heating:
        return u"Der Messdienst liest die Geräte ab und berechnet den Betrag für jede Wohnung. "
               "Er wird unverändert übernommen."_s;
    }
    Q_UNREACHABLE_RETURN({});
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
        fill(from, y, to - from, thickness, Qt::black);
    }

    void setColor(const QColor &color) { m_painter.setPen(color); }

    void fill(double x, double top, double width, double height, const QColor &color)
    {
        m_painter.fillRect(QRectF(x * m_scale, top * m_scale, width * m_scale, height * m_scale),
                           color);
    }

    void newPage()
    {
        y = bottomEdge;
        ensure(1);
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

// Alles oberhalb der Abrechnung: Briefkopf, Anschrift, Betreff und Anrede.
void drawOpening(Page &page, const Letter &letter)
{
    const Landlord &landlord = letter.landlord;
    const House &house = letter.house;
    const Tenancy &tenancy = letter.share.tenancy;
    constexpr double width = rightEdge - leftEdge;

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
    const bool ownAddress = !tenancy.street.isEmpty();
    page.text(leftEdge, width, u"%1, den %2"_s.arg(landlord.city, Format::date(letter.date)),
              Qt::AlignRight);
    for (const QString &line : withoutEmpty(
             {tenancy.salutation, tenancy.tenant, ownAddress ? tenancy.street : house.street,
              ownAddress ? tenancy.town : town(house.postalCode, house.city)})) {
        page.text(leftEdge, 85, line);
        page.y += page.height(85, line) + 0.3;
    }

    page.y = std::max(page.y + 6, 71.0);
    const QString place = withoutEmpty({house.street, town(house.postalCode, house.city)})
                              .join(u", "_s);
    page.setFont(landlord.letter.classic ? 10 : 13, true);
    if (!landlord.letter.classic) {
        page.paragraph(u"Betriebskostenabrechnung %1"_s.arg(letter.result.from.year()), 0.8);
        page.setFont(9);
        page.setColor(mutedColor);
    }
    page.paragraph(withoutEmpty({house.name == house.street ? QString() : house.name, place,
                                 letter.share.apartmentName}).join(u"  ·  "_s), 4);
    page.setColor(Qt::black);
    page.setFont(10);
    page.paragraph(letter.greeting(), 2);
}

void drawPeriods(Page &page, const Letter &letter)
{
    page.setFont(9);
    const auto period = [&page](const QString &label, const QDate &from, const QDate &to, int days) {
        page.text(leftEdge, 50, label);
        page.text(70, 60, u"%1 bis %2"_s.arg(Format::date(from), Format::date(to)));
        page.text(120, 25, u"%1 Tage"_s.arg(days), Qt::AlignRight);
        page.y += 4.8;
    };
    period(u"Abrechnungszeitraum"_s, letter.result.from, letter.result.to, letter.result.days);
    period(u"Ihr Zeitraum"_s, letter.share.from, letter.share.to, letter.share.days);
}

void drawCode(Page &page, const QString &content, double x, double size)
{
    using qrcodegen::QrCode;
    using qrcodegen::QrSegment;
    const QByteArray bytes = content.toUtf8();
    // Fehlerkorrektur M und höchstens Version 13 schreibt der Standard vor.
    const QrCode code = QrCode::encodeSegments(
        {QrSegment::makeBytes(std::vector<std::uint8_t>(bytes.begin(), bytes.end()))}, QrCode::Ecc::MEDIUM, 1, 13);
    const double module = size / code.getSize();
    for (int row = 0; row < code.getSize(); ++row) {
        for (int column = 0; column < code.getSize(); ++column) {
            // Zusammenhängende Module in einem Stück, sonst entstehen feine Lücken.
            const int start = column;
            while (column < code.getSize() && code.getModule(column, row))
                ++column;
            if (column > start)
                page.fill(x + start * module, page.y + row * module, (column - start) * module,
                          module * 1.02, Qt::black);
        }
    }
}

// Zahlungshinweis und Gruß. Bleibt zusammen auf einer Seite.
void drawEnding(Page &page, const Letter &letter)
{
    const Landlord &landlord = letter.landlord;
    const qint64 balance = letter.share.balanceCents().value_or(0);
    const QString code = landlord.letter.qrCode ? letter.paymentCode() : QString();
    constexpr double codeSize = 29;
    constexpr double codeX = rightEdge - codeSize;
    page.setFont(9.5);
    page.ensure(balance > 0 ? 52 : 30);
    const double top = page.y;

    if (balance > 0) {
        const double width = code.isEmpty() ? rightEdge - leftEdge : codeX - leftEdge - 8;
        const QString request = u"Bitte überweisen Sie %1 bis zum %2 auf folgendes Konto:"_s
                                    .arg(euro(balance), Format::date(letter.dueDate()));
        page.text(leftEdge, width, request);
        page.y += page.height(width, request) + 1.5;
        const std::pair<QString, QString> account[]{{u"Empfänger"_s, landlord.name},
                                                    {u"Bank"_s, landlord.bank},
                                                    {u"IBAN"_s, Format::iban(landlord.iban)},
                                                    {u"BIC"_s, landlord.bic},
                                                    {u"Verwendungszweck"_s, letter.reference()}};
        for (const auto &[label, value] : account) {
            if (value.isEmpty())
                continue;
            page.text(leftEdge, 36, label);
            page.text(56, width - 36, value);
            page.y += page.height(width - 36, value) + 0.5;
        }
    } else {
        page.paragraph(balance < 0 ? u"Ihr Guthaben wird auf Ihr Konto überwiesen."_s
                                   : u"Ihre Vorauszahlungen decken die Kosten genau."_s, 0);
    }
    if (!code.isEmpty()) {
        const double after = page.y;
        page.y = top;
        drawCode(page, code, codeX, codeSize);
        page.y = top + codeSize + 1.2;
        page.setFont(7.5);
        page.text(codeX - 16, codeSize + 16, u"Mit der Banking-App scannen"_s, Qt::AlignRight);
        page.setFont(9.5);
        page.y = after;
    }
    page.y += 5;
    page.text(leftEdge, 100, u"Mit freundlichen Grüßen"_s);
    page.y += 15; // Platz für die Unterschrift
    page.text(leftEdge, 100, landlord.name);
    page.y += 5;
}

void drawExplanation(Page &page, const Letter &letter)
{
    page.newPage();
    page.setFont(13, true);
    page.paragraph(u"So werden die Kosten verteilt"_s, 5);
    for (const CostKey key : {CostKey::Heating, CostKey::Area, CostKey::Unit, CostKey::Persons,
                              CostKey::Water}) {
        QStringList names;
        for (const Billing::Line &line : letter.share.lines) {
            if (line.cost.key == key)
                names << line.cost.name;
        }
        if (names.isEmpty())
            continue;
        page.ensure(30);
        page.setFont(10, true);
        page.paragraph(Billing::keyText(key), 0.8);
        page.setFont(9);
        page.setColor(mutedColor);
        page.paragraph(names.join(u", "_s), 1);
        page.setColor(Qt::black);
        page.setFont(10);
        page.paragraph(explanationText(key), 5);
    }
    page.ensure(20);
    page.paragraph(u"Wohnen Sie nicht das ganze Jahr hier, zählen bei Wohnfläche und Wohneinheit "
                   "nur Ihre Tage, zum Beispiel 59 von 365."_s, 0);
}

// Eine Tabelle über alles, wie im früheren Programm.
void drawClassic(Page &page, const Letter &letter)
{
    const Billing::Share &share = letter.share;
    page.paragraph(u"anbei übersenden wir Ihnen die Betriebskostenabrechnung für den "
                   "untenstehenden Zeitraum. Die zugrunde liegenden Belege können Sie auf Wunsch "
                   "einsehen."_s, 4);
    const bool heating = std::any_of(share.lines.begin(), share.lines.end(),
                                     [](const Billing::Line &line) {
                                         return line.cost.key == CostKey::Heating;
                                     });
    page.setFont(10, true);
    page.paragraph(heating ? u"Betriebskostenabrechnung mit Heizkosten"_s
                           : u"Betriebskostenabrechnung"_s, 1.5);
    drawPeriods(page, letter);
    page.y += 3;

    drawTableHead(page);
    for (const Billing::Line &line : share.lines) {
        const auto texts = cells(line, share, letter.result.days);
        double height = 0;
        for (size_t i = 0; i < columns.size(); ++i)
            height = std::max(height, page.height(columns[i].width, texts[i]));
        if (page.ensure(height + 2))
            drawTableHead(page);
        for (size_t i = 0; i < columns.size(); ++i)
            page.text(columns[i].x, columns[i].width, texts[i], columns[i].alignment);
        page.y += height + 1.2;
    }

    const qint64 balance = share.balanceCents().value_or(0);
    page.setFont(9);
    page.ensure(34);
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
    page.y += 6;
}

constexpr Column clearColumns[]{
    {20, 46, Qt::AlignLeft, u"Posten"},
    {66, 25, Qt::AlignRight, u"Kosten im Haus"},
    {97, 74, Qt::AlignLeft, u"Ihr Anteil daran"},
    {171, 24, Qt::AlignRight, u"Betrag"},
};

void drawClearHead(Page &page, const QString &title)
{
    page.setFont(10, true);
    page.text(leftEdge, 46, title);
    page.setFont(8);
    page.setColor(mutedColor);
    page.y += 0.6;
    for (size_t i = 1; i < std::size(clearColumns); ++i)
        page.text(clearColumns[i].x, clearColumns[i].width,
                  QString::fromUtf16(clearColumns[i].title), clearColumns[i].alignment);
    page.setColor(Qt::black);
    page.y += 4.6;
    page.line(leftEdge, rightEdge);
    page.y += 1.4;
}

// Ergebnis zuerst, darunter Heizkosten und Betriebskosten getrennt, jede Gruppe mit ihrer
// eigenen Vorauszahlung.
void drawClear(Page &page, const Letter &letter)
{
    const Billing::Share &share = letter.share;
    const qint64 balance = share.balanceCents().value_or(0);

    page.paragraph(u"hier ist Ihre Abrechnung für %1. Die Belege dazu können Sie auf Wunsch "
                   "einsehen."_s.arg(letter.result.from.year()), 3.5);

    constexpr double boxHeight = 16;
    page.fill(leftEdge, page.y, rightEdge - leftEdge, boxHeight, boxColor);
    const double top = page.y;
    page.y = top + 3;
    page.setFont(12, true);
    page.text(leftEdge + 5, 100, balance < 0 ? u"Ihr Guthaben"_s : u"Ihre Nachzahlung"_s);
    page.y = top + 8.8;
    page.setFont(9);
    page.text(leftEdge + 5, 110,
              balance > 0 ? u"Bitte bis zum %1 überweisen, siehe unten."_s
                                .arg(Format::date(letter.dueDate()))
              : balance < 0 ? u"Der Betrag wird auf Ihr Konto überwiesen."_s
                            : u"Ihre Vorauszahlungen decken die Kosten genau."_s);
    page.y = top + 4;
    page.setFont(18, true);
    page.text(120, rightEdge - 125, euro(std::abs(balance)), Qt::AlignRight);
    page.y = top + boxHeight + 4;

    drawPeriods(page, letter);
    page.y += 2.5;

    const auto group = [&](const QString &title, bool heating, qint64 prepaid) {
        QList<Billing::Line> lines;
        qint64 sum = 0;
        for (const Billing::Line &line : share.lines) {
            if ((line.cost.key == CostKey::Heating) == heating) {
                lines.append(line);
                sum += line.amountCents;
            }
        }
        if (lines.isEmpty() && prepaid == 0)
            return;
        page.ensure(30);
        drawClearHead(page, title);
        page.setFont(8.5);
        for (const Billing::Line &line : std::as_const(lines)) {
            const QString texts[]{line.cost.name, euro(line.cost.amountCents.value_or(0)),
                                  basis(line, share, letter.result.days), euro(line.amountCents)};
            double height = 0;
            for (size_t i = 0; i < std::size(texts); ++i)
                height = std::max(height, page.height(clearColumns[i].width, texts[i]));
            if (page.ensure(height + 2)) {
                drawClearHead(page, title);
                page.setFont(8.5);
            }
            for (size_t i = 0; i < std::size(texts); ++i)
                page.text(clearColumns[i].x, clearColumns[i].width, texts[i],
                          clearColumns[i].alignment);
            page.y += height + 0.8;
        }
        page.ensure(16);
        page.y += 0.3;
        page.line(97, rightEdge, 0.1);
        page.y += 1;
        const auto total = [&page](const QString &label, const QString &amount, bool bold) {
            page.setFont(8.5, bold);
            page.text(97, 74, label);
            page.text(161, 34, amount, Qt::AlignRight);
            page.y += 4.1;
        };
        total(u"Ihr Anteil"_s, euro(sum), false);
        total(u"Ihre Vorauszahlung"_s, prepaid > 0 ? u"− "_s + euro(prepaid) : euro(0), false);
        const qint64 rest = sum - prepaid;
        total(rest < 0 ? u"Zu viel gezahlt"_s : u"Noch offen"_s, euro(std::abs(rest)), true);
        page.y += 3;
    };
    group(u"Heizkosten"_s, true, share.heatingPrepaidCents.value_or(0));
    group(u"Betriebskosten"_s, false, share.operatingPrepaidCents.value_or(0));

    page.ensure(12);
    page.line(leftEdge, rightEdge, 0.4);
    page.y += 2;
    page.setFont(10, true);
    page.text(leftEdge, 140, balance < 0 ? u"Ihr Guthaben insgesamt"_s
                                         : u"Ihre Nachzahlung insgesamt"_s);
    page.text(150, rightEdge - 150, euro(std::abs(balance)), Qt::AlignRight);
    page.y += 8;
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

QString Letter::reference() const
{
    // Höchstens 140 Zeichen passen in eine Überweisung.
    return u"Nebenkosten %1, %2, %3"_s
        .arg(QString::number(result.from.year()), share.apartmentName, share.tenancy.tenant)
        .left(140);
}

QString Letter::paymentCode() const
{
    const qint64 balance = share.balanceCents().value_or(0);
    if (balance <= 0 || landlord.iban.isEmpty())
        return {};
    const QString amount = u"EUR%1.%2"_s.arg(balance / 100).arg(balance % 100, 2, 10, u'0');
    QString bic = landlord.bic.toUpper();
    bic.remove(u' ');
    return QStringList{u"BCD"_s, u"002"_s, u"1"_s, u"SCT"_s, bic, landlord.name.left(70),
                       landlord.iban, amount, QString(), QString(), reference()}.join(u'\n');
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
    drawOpening(page, *this);
    if (landlord.letter.classic)
        drawClassic(page, *this);
    else
        drawClear(page, *this);
    drawEnding(page, *this);
    if (landlord.letter.explanation)
        drawExplanation(page, *this);
    return painter.end();
}

Letter Letter::sample(const Landlord &landlord)
{
    Letter letter;
    letter.landlord = landlord;
    const auto fallback = [](QString &value, const QString &example) {
        if (value.isEmpty())
            value = example;
    };
    fallback(letter.landlord.name, u"Erika Beispiel"_s);
    fallback(letter.landlord.street, u"Hauptstraße 1"_s);
    fallback(letter.landlord.city, u"Musterstadt"_s);
    fallback(letter.landlord.iban, u"DE89370400440532013000"_s); // offizielles Beispiel
    letter.house.name = u"Mehrfamilienhaus"_s;
    letter.house.street = u"Musterweg 5"_s;
    letter.house.postalCode = u"12345"_s;
    letter.house.city = u"Musterstadt"_s;
    letter.date = QDate::currentDate();

    Statement statement;
    statement.year = letter.date.year() - 1;
    statement.costs = {{u"Heizungskosten"_s, CostKey::Heating, 600000},
                       {u"Wasser"_s, CostKey::Water, 100000, true},
                       {u"Kanal-Gebühren"_s, CostKey::Persons, 150000},
                       {u"Müllbeseitigung"_s, CostKey::Persons, 110000},
                       {u"Allgemeinstrom"_s, CostKey::Persons, 40000},
                       {u"Gartenarbeiten"_s, CostKey::Unit, 100000},
                       {u"Schornsteinfeger"_s, CostKey::Area, 8000},
                       {u"Grundsteuer"_s, CostKey::Area, 110000},
                       {u"Gebäudeversicherung"_s, CostKey::Area, 350000}};
    statement.tenants.insert(u"a"_s, {82000, 45000, 90000, 70000});
    statement.tenants.insert(u"b"_s, {518000, 255000, 0, 0});
    QList<Apartment> apartments;
    for (int i = 1; i <= 6; ++i)
        apartments.append({QString::number(i), {}, u"Wohnung %1"_s.arg(i), 7000});
    const QDate start(statement.year - 3, 1, 1);
    Tenancy tenant{u"a"_s, u"2"_s, u"Max Muster"_s, start, {}, 1,
                   {{QDate(statement.year, 7, 1), 2}}};
    tenant.salutation = u"Herr"_s;
    const Tenancy others{u"b"_s, u"1"_s, u"Übrige"_s, start, {}, 9};
    letter.result = Billing::calculate(statement, apartments, {tenant, others});
    letter.share = letter.result.shares.at(1);
    return letter;
}
