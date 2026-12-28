#include "PdfTable.h"

#include "Format.h"

using namespace Qt::StringLiterals;

bool PdfTable::write(QIODevice *device, const QString &title, const House &house,
                     const QDate &date, const std::function<void(PdfPage &)> &draw)
{
    QPdfWriter writer(device);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageOrientation(QPageLayout::Landscape);
    writer.setPageMargins({0, 0, 0, 0});
    writer.setResolution(1200);
    writer.setTitle(title);
    QPainter painter;
    if (!painter.begin(&writer))
        return false;
    PdfPage page(writer, painter, edges);

    page.y = 14;
    page.setFont(9);
    page.text(edges.left, edges.right - edges.left, u"Erstellt am "_s + Format::date(date),
              Qt::AlignRight);
    page.setFont(14, true);
    page.paragraph(title, 0.8);
    page.setFont(10);
    QStringList place{house.name};
    if (!house.street.isEmpty() && house.street != house.name)
        place << house.street;
    const QString town = u"%1 %2"_s.arg(house.postalCode, house.city).trimmed();
    if (!town.isEmpty())
        place << town;
    page.paragraph(place.join(u", "_s), 5);

    draw(page);
    return painter.end();
}
