#include "IncomeTable.h"
#include "Letter.h"
#include "WaterTable.h"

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
        QTest::newRow("firma") << u"Damen und Herren"_s << u"Muster GmbH"_s << neutral;
    }

    void title_data()
    {
        QTest::addColumn<QString>("salutation");
        QTest::addColumn<QString>("title");
        QTest::addColumn<QString>("expected");
        const QString dr = u"Dr."_s;
        QTest::newRow("herr dr") << u"Herr"_s << dr << u"Sehr geehrter Herr Dr. Muster,"_s;
        QTest::newRow("frau dr") << u"Frau"_s << dr << u"Sehr geehrte Frau Dr. Muster,"_s;
        QTest::newRow("prof") << u"Herr"_s << u"Prof."_s
                              << u"Sehr geehrter Herr Professor Muster,"_s;
        QTest::newRow("prof dr") << u"Frau"_s << u"Prof. Dr."_s
                                 << u"Sehr geehrte Frau Professorin Muster,"_s;
        QTest::newRow("keine") << QString() << dr << u"Sehr geehrte Damen und Herren,"_s;
    }

    void title()
    {
        QFETCH(const QString, salutation);
        QFETCH(const QString, title);
        Letter letter = example(1);
        letter.share.tenancy.salutation = salutation;
        letter.share.tenancy.title = title;
        letter.share.tenancy.tenant = u"Eva Muster"_s;
        QTEST(letter.greeting(), "expected");
        letter.share.tenancy.tenant = u"Dr. Eva Muster"_s; // Titel schon im Namen
        QTEST(letter.greeting(), "expected");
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
                 u"EUR73.05\n\n\nNebenkosten 2025, EG, Max Muster"_s);
        letter.share.tenancy.tenant = QString(300, u'x');
        QCOMPARE(letter.reference().size(), 140);
        letter.landlord.name = QString(300, u'x');
        QCOMPARE(pages(letter), 1); // auch der längste Inhalt passt in den Code
        letter.share.operatingPrepaidCents = 10000;
        QVERIFY(letter.paymentCode().isEmpty());
        letter.share.operatingPrepaidCents = 20000;
        QVERIFY(letter.paymentCode().isEmpty()); // Guthaben
    }

    void waterTableGroupsMeters()
    {
        WaterTable table = waterExample(7);
        QCOMPARE(table.groups(), QStringList({u"Bad"_s, u"Keller"_s}));
        QCOMPARE(table.fileName(), u"Wasserstände 2025 - Haus 1_2 - 2026-03-16.pdf"_s);
        // Ein getauschter Zähler in einer Wohnung bekommt keine eigenen Spalten.
        table.result.shares[2].lines.append({u"x"_s, u"Bad neu"_s, u"1111"_s, 0, {}, 9000});
        QCOMPARE(table.groups(), QStringList({u"Bad"_s, u"Keller"_s}));
        QCOMPARE(pages(table), 1);
        table.result.shares[0].lines[0].endMilli.reset(); // noch nicht abgelesen
        table.result.shares[1].lines.clear();
        QCOMPARE(pages(table), 1);
        QCOMPARE(pages(waterExample(12)), 1);
        // Mit Hauptwasseruhr, auch solange sie noch nicht abgelesen ist.
        WaterTable main = waterExample(7);
        main.result.totalMilli = 378000;
        main.result.mainLines = {{u"h"_s, u"Hauptwasseruhr"_s, u"7"_s, 100000, {}, {}}};
        QCOMPARE(WaterTable::assignedText(main.result), u"Wasser zugeordnet: 378 m³"_s);
        QCOMPARE(WaterTable::restText(main.result), u"Hauptwasseruhr fehlt noch"_s);
        QCOMPARE(pages(main), 1);
        main.result.mainLines[0].endMilli = 490500;
        main.result.mainMilli = 390500;
        QCOMPARE(WaterTable::assignedText(main.result), u"Wasser zugeordnet: 378 von 390,5 m³"_s);
        QCOMPARE(WaterTable::restText(main.result), u"12,5 m³ nicht zugeordnet"_s);
        QCOMPARE(pages(main), 1);
        main.result.mainMilli = 377000;
        QCOMPARE(WaterTable::restText(main.result), u"1 m³ zu viel"_s);
        QCOMPARE(pages(waterExample(30)), 3);
        for (Water::Share &share : table.result.shares)
            share.lines.clear();
        QVERIFY(table.groups().isEmpty());
        QCOMPARE(pages(table), 1);
    }

    void incomeTableFitsOnOnePage()
    {
        IncomeTable table = incomeExample(16);
        QCOMPARE(table.fileName(), u"Einnahmen 2026-10 - Haus 1_2 - 2026-10-09.pdf"_s);
        QCOMPARE(pages(table), 1);
        QCOMPARE(pages(incomeExample(40)), 2);
        QCOMPARE(pages(incomeExample(0)), 1);
        table.result.lines[0] = {table.result.lines.at(0).apartment, {}, {}, {}}; // leer
        table.result.lines[1].payment = {};
        QCOMPARE(pages(table), 1);
    }

private:
    static IncomeTable incomeExample(int count)
    {
        QList<Apartment> apartments;
        QList<Tenancy> tenancies;
        for (int i = 0; i < count; ++i) {
            const QString id = QString::number(i);
            apartments.append({id, {}, u"Wohnung "_s + id, 7000});
            Tenancy tenancy{id, id, u"Mieter "_s + id, {2020, 1, 1}, {}};
            tenancy.payments = {{{}, 61000, {}, 18500, 8000}};
            if (i < 3) // Mieterhöhung
                tenancy.payments.append({{2026, 11, 1}, 64000, {}, 18500, 8000});
            tenancies.append(tenancy);
        }
        return {{{}, u"Haus 1/2"_s, u"Musterweg 1"_s, u"12345"_s, u"Musterstadt"_s},
                Income::evaluate({2026, 10, 1}, apartments, tenancies), QDate(2026, 10, 9)};
    }

    static WaterTable waterExample(int tenants)
    {
        WaterTable table{{{}, u"Haus 1/2"_s, u"Musterweg 1"_s, u"12345"_s, u"Musterstadt"_s},
                         2025, {}, QDate(2026, 3, 16)};
        for (int i = 0; i < tenants; ++i) {
            Water::Share share;
            share.tenancy = {{}, {}, u"Mieter %1"_s.arg(i), {2020, 1, 1}, {}};
            share.apartmentName = u"Wohnung %1"_s.arg(i);
            share.from = QDate(2025, 1, 1);
            share.to = QDate(2025, 12, 31);
            share.lines = {{u"a"_s, u"Bad"_s, u"1001"_s, 35000, {}, 82000},
                           {u"b"_s, u"Keller"_s, u"1002"_s, 18000, {}, 25000}};
            share.sumMilli = 54000;
            table.result.shares.append(share);
        }
        return table;
    }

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

    template<typename Document>
    static qsizetype pages(const Document &letter)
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
