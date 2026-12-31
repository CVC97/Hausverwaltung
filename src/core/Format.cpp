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

std::optional<QDate> Format::parseMonth(const QString &text)
{
    return parseDate(QStringLiteral("1.") + text.trimmed());
}

QString Format::month(const QDate &day)
{
    return day.toString(QStringLiteral("MM.yyyy"));
}

QString Format::monthName(const QDate &day)
{
    static const QLocale german(QLocale::German, QLocale::Germany);
    return german.toString(day, QStringLiteral("MMMM yyyy"));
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

std::optional<qint64> Format::parseMoney(const QString &text)
{
    static const QRegularExpression pattern(
        QStringLiteral("^(?:([0-9]{1,3}(?:\\.[0-9]{3}){1,2})(?:,([0-9]{1,2}))?"
                       "|([0-9]{1,7})(?:[.,]([0-9]{1,2}))?)\\s*(?:€|EUR)?$"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = pattern.match(text.trimmed());
    if (!match.hasMatch())
        return std::nullopt;
    const bool grouped = match.hasCaptured(1);
    const QString euros = match.captured(grouped ? 1 : 3).remove(QLatin1Char('.'));
    const QString cents = match.captured(grouped ? 2 : 4).leftJustified(2, QLatin1Char('0'));
    return euros.toLongLong() * 100 + cents.toLongLong();
}

QString Format::money(qint64 cents)
{
    return QStringLiteral("%1,%2").arg(number(cents / 100)).arg(cents % 100, 2, 10,
                                                                QLatin1Char('0'));
}

QString Format::shortMoney(qint64 cents)
{
    return cents % 100 == 0 ? number(cents / 100) : money(cents);
}

std::optional<qint64> Format::parseVolume(const QString &text)
{
    static const QRegularExpression pattern(
        QStringLiteral("^([0-9]{1,6})(?:,([0-9]{1,3}))?\\s*(?:m³|m3|cbm)?$"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = pattern.match(text.trimmed());
    if (!match.hasMatch())
        return std::nullopt;
    return match.captured(1).toLongLong() * 1000
        + match.captured(2).leftJustified(3, QLatin1Char('0')).toLongLong();
}

QString Format::volume(qint64 milli)
{
    QString text = QStringLiteral("%1,%2").arg(milli / 1000).arg(milli % 1000, 3, 10,
                                                                 QLatin1Char('0'));
    while (text.endsWith(QLatin1Char('0')))
        text.chop(1);
    if (text.endsWith(QLatin1Char(',')))
        text.chop(1);
    return text;
}

QString Format::number(qint64 value)
{
    static const QLocale german(QLocale::German, QLocale::Germany);
    return german.toString(value);
}

std::optional<QString> Format::parseIban(const QString &text)
{
    static const QRegularExpression pattern(QStringLiteral("^[A-Z]{2}[0-9]{2}[A-Z0-9]{11,30}$"));
    QString iban = text.toUpper();
    iban.remove(QRegularExpression(QStringLiteral("\\s")));
    if (!pattern.match(iban).hasMatch()
        || (iban.startsWith(QLatin1String("DE")) && iban.size() != 22))
        return std::nullopt;
    // ISO 13616: die ersten vier Zeichen ans Ende, Buchstaben als Zahlen, Rest bei 97 ist 1.
    int remainder = 0;
    const QString rotated = iban.mid(4) + iban.left(4);
    for (const QChar c : rotated) {
        const int value = c.isDigit() ? c.digitValue() : c.unicode() - u'A' + 10;
        remainder = (remainder * (value > 9 ? 100 : 10) + value) % 97;
    }
    return remainder == 1 ? std::optional(iban) : std::nullopt;
}

QString Format::iban(const QString &iban)
{
    QString text;
    for (qsizetype i = 0; i < iban.size(); i += 4)
        text += iban.mid(i, 4) + QLatin1Char(' ');
    return text.trimmed();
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
