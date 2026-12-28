#include "InputRule.h"

#include "Format.h"

#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace {

bool matches(const QString &pattern, const QString &text)
{
    return QRegularExpression(QRegularExpression::anchoredPattern(pattern)).match(text).hasMatch();
}

// Ob part der Anfang (oder das Ganze) eines Tages, Monats oder Jahres ist.
bool datePartOk(qsizetype index, const QString &part)
{
    switch (index) {
    case 0:
        return matches(u"|[0-9]|0[1-9]|[12][0-9]|3[01]"_s, part);
    case 1:
        return matches(u"|[0-9]|0[1-9]|1[0-2]"_s, part);
    case 2:
        return matches(u"[0-9]{0,2}|(?:19|20)[0-9]{1,2}"_s, part);
    default:
        return false;
    }
}

// Ob nach dem Tag oder Monat nur noch ein Punkt folgen kann: „12“, aber auch „4“.
bool datePartFull(qsizetype index, const QString &part)
{
    return part.size() == 2
        || (part.size() == 1 && part.at(0) > (index == 0 ? u'3' : u'1'));
}

// Bei Monaten fehlt der Tag, die Teile beginnen dann mit first = 1.

// Am Ende weitergeschrieben: Punkte ergänzen und das zuletzt Getippte prüfen, bei Eingefügtem
// alles.
bool extendDate(QString &text, bool pasted, qsizetype first)
{
    QStringList parts = text.split(u'.');
    for (qsizetype i = 0; i < 2 - first && i < parts.size(); ++i) {
        const bool last = i == parts.size() - 1;
        if (!last && parts.at(i).isEmpty())
            return false; // zwei Punkte hintereinander
        if (last && parts.at(i).size() > 2) { // „0104“: Punkt fehlt
            parts.append(parts.at(i).mid(2));
            parts[i].truncate(2);
        } else if (last && datePartOk(first + i, parts.at(i))
                   && datePartFull(first + i, parts.at(i))) {
            parts.append(QString());
            break;
        }
    }
    // Das letzte Stück ist leer, wenn gerade ein Punkt dazukam; dann zählt das davor.
    const qsizetype begin = pasted ? 0 : std::max<qsizetype>(0, parts.size() - 2);
    for (qsizetype i = begin; i < parts.size(); ++i) {
        if (!datePartOk(first + i, parts.at(i)))
            return false;
    }
    text = parts.join(u'.');
    return true;
}

// Mitten im Datum geschrieben: Solange nicht alle Teile stehen, ist noch alles offen.
bool changeDate(const QString &text, qsizetype first)
{
    const QStringList parts = text.split(u'.');
    if (parts.size() < 3 - first)
        return text.size() <= 10;
    for (qsizetype i = 0; i < parts.size(); ++i) {
        if (!datePartOk(first + i, parts.at(i)))
            return false;
    }
    return true;
}

// Entfernt mitkopierte Einheiten und Leerzeichen.
void removeUnit(QString &text, const QString &units)
{
    static const QRegularExpression space(u"\\s"_s);
    text.remove(space);
    text.remove(QRegularExpression(u"(?:%1)$"_s.arg(units),
                                   QRegularExpression::CaseInsensitiveOption));
}

std::optional<QDate> parseDate(const QString &text)
{
    const QStringList parts = text.split(u'.');
    if (parts.size() != 3 || parts.at(2).size() != 2)
        return Format::parseDate(text);
    // Zweistellige Jahre: bis zehn Jahre in die Zukunft, sonst im vorigen Jahrhundert.
    const int year = 2000 + parts.at(2).toInt();
    const bool future = year > QDate::currentDate().year() + 10;
    return Format::parseDate(u"%1.%2.%3"_s.arg(parts.at(0), parts.at(1))
                                 .arg(future ? year - 100 : year));
}

std::optional<qint64> parseMoney(QString text)
{
    if (text.contains(u',')) // „1.2345,00“ nach einer Änderung in der Mitte
        text.remove(u'.');
    return Format::parseMoney(text);
}

} // namespace

bool InputRule::accept(QString &input, int &pos) const
{
    const bool atEnd = pos >= input.size();
    const bool typed = input.size() == m_previous.size() + 1; // ein Zeichen, nicht eingefügt

    switch (m_kind) {
    case Text:
        return true;
    case Date:
    case Month:
        // Der Ziffernblock hat ein Komma, wo hier ein Punkt gebraucht wird.
        for (const QChar separator : {u',', u'-', u'/'})
            input.replace(separator, u'.');
        if (!typed)
            input = input.trimmed();
        break;
    case Year:
    case Count:
    case Number:
        if (!typed)
            input = input.trimmed();
        break;
    case Money:
        removeUnit(input, u"€|EUR"_s);
        break;
    case Area:
        removeUnit(input, u"m²|m2|qm"_s);
        break;
    case Volume:
        removeUnit(input, u"m³|m3|cbm"_s);
        // Getippt ist ein Punkt eindeutig. Eingefügt könnte „1.234“ auch 1234 heißen.
        if (typed)
            input.replace(u'.', u',');
        break;
    }
    if (atEnd)
        pos = static_cast<int>(input.size());
    pos = std::min(pos, static_cast<int>(input.size()));

    static const QString digits = u"[0-9]*"_s;
    const QString allowed = m_kind == Year || m_kind == Count || m_kind == Number
        ? digits
        : m_kind == Date || m_kind == Month ? u"[0-9.]*"_s : m_kind == Volume ? u"[0-9,]*"_s : u"[0-9.,]*"_s;
    if (!matches(allowed, input))
        return false;
    if (input == m_previous || input.size() < m_previous.size())
        return true;

    switch (m_kind) {
    case Text:
        return true;
    case Date:
    case Month:
        if (!atEnd)
            return changeDate(input, m_kind == Month ? 1 : 0);
        if (!extendDate(input, !typed, m_kind == Month ? 1 : 0))
            return false;
        pos = static_cast<int>(input.size());
        return true;
    case Year:
        return atEnd ? matches(u"|[12]|19[0-9]{0,2}|20[0-9]{0,2}"_s, input) : input.size() <= 4;
    case Count:
        return input.size() <= 2;
    case Number:
        return input.size() <= 4;
    case Money:
        return atEnd ? matches(u"[0-9]{0,7}|[0-9]{1,7}[.,][0-9]{0,2}"
                               u"|[0-9]{1,3}(?:\\.[0-9]{3})?\\.[0-9]{0,3}"
                               u"|[0-9]{1,3}(?:\\.[0-9]{3}){1,2},[0-9]{0,2}"_s, input)
                     : matches(u"[0-9.]{0,10}(?:,[0-9]{0,2})?"_s, input);
    case Area:
        return matches(u"[0-9]{0,5}|[0-9]{%1,5}[.,][0-9]{0,2}"_s.arg(atEnd ? 1 : 0), input);
    case Volume:
        return matches(u"[0-9]{0,6}|[0-9]{%1,6},[0-9]{0,3}"_s.arg(atEnd ? 1 : 0), input);
    }
    Q_UNREACHABLE_RETURN(false);
}

QValidator::State InputRule::validate(QString &input, int &pos) const
{
    QString text = input;
    int cursor = pos;
    if (!accept(text, cursor))
        return Invalid;
    input = text;
    pos = cursor;
    m_previous = text;
    return Acceptable;
}

QString InputRule::normalized(const QString &text) const
{
    QString value = text;
    if (m_kind == Money || m_kind == Area || m_kind == Volume) {
        if (value.endsWith(u',') || value.endsWith(u'.'))
            value.chop(1);
    }
    switch (m_kind) {
    case Text:
    case Year:
        break;
    case Date:
        if (const auto date = parseDate(value))
            return Format::date(*date);
        break;
    case Month:
        if (const auto date = parseDate(u"1."_s + value))
            return Format::month(*date);
        break;
    case Count:
    case Number:
        if (!value.isEmpty())
            return QString::number(value.toInt());
        break;
    case Money:
        if (const auto cents = parseMoney(value))
            return Format::money(*cents);
        break;
    case Area:
        if (const auto centi = Format::parseArea(value))
            return Format::area(*centi);
        break;
    case Volume:
        if (const auto milli = Format::parseVolume(value))
            return Format::volume(*milli);
        break;
    }
    return text;
}

QString InputRule::problem(const QString &text) const
{
    if (text.isEmpty())
        return {};
    const QString value = normalized(text);
    switch (m_kind) {
    case Text:
    case Count:
    case Number:
        return {};
    case Date:
        if (Format::parseDate(value))
            return {};
        return matches(u"[0-9]{1,2}\\.[0-9]{1,2}\\.[0-9]{4}"_s, value)
            ? u"Dieses Datum gibt es nicht"_s : u"Das Datum ist unvollständig"_s;
    case Month:
        return Format::parseMonth(value) ? QString() : u"Der Monat ist unvollständig"_s;
    case Year:
        return matches(u"(?:19|20)[0-9]{2}"_s, value) ? QString() : u"Bitte vierstellig"_s;
    case Money:
        return Format::parseMoney(value) ? QString() : u"Betrag prüfen"_s;
    case Area:
        return Format::parseArea(value) ? QString() : u"Bitte prüfen"_s;
    case Volume:
        return Format::parseVolume(value) ? QString() : u"Bitte prüfen"_s;
    }
    Q_UNREACHABLE_RETURN({});
}
