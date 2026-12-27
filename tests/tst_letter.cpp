#include "Letter.h"

#include <QBuffer>
#include <QTest>

using namespace Qt::StringLiterals;

class TestLetter : public QObject
{
    Q_OBJECT

private slots:
    void greeting_data()
    {
        QTest::addColumn<QString>("salutation");
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("expected");
        const QString neutral = u"Sehr geehrte Damen und Herren,"_s;
        QTest::newRow("herr") << u"Herr"_s << u"Max Muster"_s << u"Sehr geehrter Herr Muster,"_s;
        QTest::newRow("frau") << u"Frau"_s << u"Anna Maria Muster"_s << u"Sehr geehrte Frau Muster,"_s;
        QTest::newRow("von") << u"Frau"_s << u"Eva von der Heide"_s
                             << u"Sehr geehrte Frau von der Heide,"_s;
        QTest::newRow("familie") << u"Familie"_s << u"Muster"_s << u"Sehr geehrte Familie Muster,"_s;
        QTest::newRow("zwei") << u"Familie"_s << u"Eva und Max Muster"_s << neutral;
        QTest::newRow("keine") << QString() << u"Max Muster"_s << neutral;
    }

    void greeting()
    {
        QFETCH(QString, salutation);
        QFETCH(QString, name);
        Letter letter = example(1);
        letter.share.tenancy.salutation = salutation;
        letter.share.tenancy.tenant = name;
        QTEST(letter.greeting(), "expected");
    }

    void missingDetailsAreNamed()
    {
        Letter letter = example(1);
        QCOMPARE(letter.problem(), QString());

        letter.landlord.iban.clear();
        QVERIFY(letter.problem().contains(u"IBAN"_s));
        letter.share.operatingPrepaidCents = 1000000; // Guthaben braucht kein Konto
        QCOMPARE(letter.problem(), QString());

        letter.house.street.clear();
        QVERIFY(letter.problem().contains(u"Anschrift des Mieters"_s));
        letter.share.tenancy.street = u"Neuer Weg 2"_s;
        QCOMPARE(letter.problem(), QString());

        letter.landlord.city.clear();
        QVERIFY(letter.problem().contains(u"Vermieters"_s));
        letter.share.heatingPrepaidCents.reset();
        QVERIFY(letter.problem().contains(u"unvollständig"_s));
    }

    void fileNameIsAllowedEverywhere()
    {
        Letter letter = example(1);
        letter.share.apartmentName = u"1. OG / links"_s;
        QCOMPARE(letter.fileName(),
                 u"Abrechnung 2025 - 1. OG _ links - Max Muster - 2026-03-16.pdf"_s);
    }

    void pagesFollowContent()
    {
        for (const bool classic : {false, true}) {
            Letter letter = example(10); // so viele Posten wie im Beispiel des Auftraggebers
            letter.landlord.letter.classic = classic;
            QCOMPARE(pages(letter), 1);
            letter.landlord.letter.explanation = true;
            QCOMPARE(pages(letter), 2);
            letter = example(40);
            letter.landlord.letter.classic = classic;
            QCOMPARE(pages(letter), 2);
        }
        // Ein Posten Heizkosten und neun weitere passen in beiden Gestaltungen auf eine Seite.
        Letter full = Letter::sample(example(1).landlord);
        full.share.lines.append(full.share.lines.constLast());
        QCOMPARE(full.share.lines.size(), 10);
        for (const bool classic : {false, true}) {
            full.landlord.letter.classic = classic;
            QCOMPARE(pages(full), 1);
        }
    }

    void paymentCodeFollowsStandard()
    {
        Letter letter = example(1);
        letter.share.operatingPrepaidCents = 2695;
        QCOMPARE(letter.dueDate(), QDate(2026, 3, 30));
        QCOMPARE(letter.paymentCode(),
                 u"BCD\n002\n1\nSCT\nMUSTDEFFXXX\nErika Beispiel\nDE89370400440532013000\n"
                 "EUR73.05\n\n\nNebenkosten 2025, EG, Max Muster"_s);
        letter.share.tenancy.tenant = QString(300, u'x');
        QCOMPARE(letter.reference().size(), 140);
        letter.landlord.name = QString(300, u'x');
        QCOMPARE(pages(letter), 1); // auch der längste Inhalt passt in den Code
        letter.share.operatingPrepaidCents = 10000;
        QVERIFY(letter.paymentCode().isEmpty());
        letter.share.operatingPrepaidCents = 20000;
        QVERIFY(letter.paymentCode().isEmpty()); // Guthaben
    }

private:
    static Letter example(int lines)
    {
        Letter letter;
        letter.landlord = {u"Erika Beispiel"_s, u"Hauptstr. 1"_s, u"12345"_s, u"Musterstadt"_s,
                           u"01234/567"_s, u"01234/568"_s, u"erika@example.org"_s, u"Musterbank"_s,
                           u"DE89370400440532013000"_s, u"MUSTDEFFXXX"_s, {}};
        letter.house.name = u"Mehrfamilienhaus"_s;
        letter.house.street = u"Musterweg 1"_s;
        letter.house.postalCode = u"12345"_s;
        letter.house.city = u"Musterstadt"_s;
        letter.date = QDate(2026, 3, 16);

        Statement statement;
        statement.year = 2025;
        for (int i = 0; i < lines; ++i)
            statement.costs.append({u"Posten %1"_s.arg(i), CostKey::Area, 10000});
        statement.tenants.insert(u"t"_s, {{}, {}, 0, 0});
        letter.result = Billing::calculate(
            statement, {{u"a"_s, {}, u"EG"_s, 5000}},
            {{u"t"_s, u"a"_s, u"Max Muster"_s, {2020, 1, 1}, {}, 1}});
        letter.share = letter.result.shares.at(0);
        return letter;
    }

    static qsizetype pages(const Letter &letter)
    {
        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        if (!letter.writePdf(&buffer) || !buffer.data().startsWith("%PDF"))
            return -1;
        return buffer.data().count("/Type /Page\n");
    }
};

QTEST_MAIN(TestLetter)
#include "tst_letter.moc"
