#include "Format.h"

#include <QCollator>
#include <QRegularExpression>

QString Format::cleaned(const QString &text)
{
    const QString trimmed = text.trimmed();
    return trimmed.isNull() ? QStringLiteral("") : trimmed;
}

std::optional<QDate> Format::parseDate(const QString &text)
{
    static const QRegularExpression pattern(
        QStringLiteral("^([0-9]{1,2})\\.([0-9]{1,2})\\.([0-9]{4})$"));
    const QRegularExpressionMatch match = pattern.match(text.trimmed());
    if (!match.hasMatch())
        return std::nullopt;
    const QDate date(match.captured(3).toInt(), match.captured(2).toInt(),
                     match.captured(1).toInt());
    if (!date.isValid() || date.year() < 1900)
        return std::nullopt;
    return date;
}

QString Format::date(const QDate &date)
{
    return date.toString(QStringLiteral("dd.MM.yyyy"));
}

std::optional<int> Format::parseArea(const QString &text)
{
    static const QRegularExpression pattern(
        QStringLiteral("^([0-9]{1,5})(?:[.,]([0-9]{1,2}))?\\s*(?:m²|m2|qm)?$"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = pattern.match(text.trimmed());
    if (!match.hasMatch())
        return std::nullopt;
    const int centi = match.captured(1).toInt() * 100
        + match.captured(2).leftJustified(2, QLatin1Char('0')).toInt();
    if (centi == 0)
        return std::nullopt;
    return centi;
}

QString Format::area(int centi)
{
    return QStringLiteral("%1,%2").arg(centi / 100).arg(centi % 100, 2, 10, QLatin1Char('0'));
}

bool Format::naturalLess(const QString &a, const QString &b)
{
    static const QCollator collator = [] {
        QCollator c(QLocale(QLocale::German, QLocale::Germany));
        c.setNumericMode(true);
        c.setCaseSensitivity(Qt::CaseInsensitive);
        return c;
    }();
    return collator.compare(a, b) < 0;
}
