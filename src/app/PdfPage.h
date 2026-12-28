#pragma once

#include <QPainter>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QString>

// Dateiname mit Endung, der auf jedem System erlaubt ist.
inline QString pdfFileName(QString name)
{
    static const QRegularExpression forbidden(QStringLiteral("[\\\\/:*?\"<>|\\x00-\\x1f]"));
    return name.replace(forbidden, QStringLiteral("_")) + QStringLiteral(".pdf");
}

// Zeichnet von oben nach unten; alle Maße in Millimetern ab Blattrand.
class PdfPage
{
public:
    // Bis wohin geschrieben wird.
    struct Edges
    {
        double left;
        double right;
        double bottom;
    };

    PdfPage(QPdfWriter &writer, QPainter &painter, const Edges &edges)
        : m_writer(writer), m_painter(painter), m_scale(writer.resolution() / 25.4), m_edges(edges)
    {
    }

    double y = 0;

    void setFont(double points, bool bold = false)
    {
        QFont font(QStringLiteral("Inter"));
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
        text(m_edges.left, m_edges.right - m_edges.left, content, alignment);
        y += height(m_edges.right - m_edges.left, content) + gap;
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

    // Für Tabellen: Text in der Mitte eines Kästchens, mit etwas Abstand zum Rand.
    void cell(double x, double top, double width, double height, const QString &content,
              Qt::Alignment alignment)
    {
        const double inner = width - 3;
        y = top + (height - this->height(inner, content)) / 2;
        text(x + 1.5, inner, content, alignment);
    }

    void vertical(double x, double top, double height, double thickness)
    {
        fill(x, top, thickness, height, Qt::black);
    }

    void horizontal(double from, double to, double top, double thickness)
    {
        fill(from, top, to - from + thickness, thickness, Qt::black);
    }

    void newPage()
    {
        y = m_edges.bottom;
        ensure(1);
    }

    // Beginnt eine neue Seite, wenn der nächste Block nicht mehr passt.
    bool ensure(double needed)
    {
        if (y + needed <= m_edges.bottom)
            return false;
        m_writer.newPage();
        ++m_number;
        const QFont font = m_painter.font();
        y = 15;
        setFont(8.5);
        text(m_edges.left, m_edges.right - m_edges.left, QStringLiteral("Seite %1").arg(m_number), Qt::AlignRight);
        m_painter.setFont(font);
        y = 25;
        return true;
    }

private:
    QPdfWriter &m_writer;
    QPainter &m_painter;
    double m_scale;
    Edges m_edges;
    int m_number = 1;
};
