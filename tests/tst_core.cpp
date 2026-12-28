#include "ApartmentRepository.h"
#include "Billing.h"
#include "Database.h"
#include "DeviationRepository.h"
#include "Format.h"
#include "HouseRepository.h"
#include "LandlordRepository.h"
#include "StatementRepository.h"
#include "TenancyRepository.h"

#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestCore : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
        m_file = m_dir->filePath(u"test.sqlite"_s);
        m_db = std::make_unique<Database>();
        QVERIFY2(m_db->open(m_file), qPrintable(m_db->errorString()));
    }

    void cleanup() { m_db.reset(); }

    void housesSurviveReopening()
    {
        {
            HouseRepository repository(*m_db);
            House b{{}, u"Müllerstraße"_s, u"Müllerstraße 5"_s, u"01067"_s, u"Dresden"_s};
            House a{{}, u"  altbau "_s, {}, {}, {}};
            QVERIFY2(repository.save(b), qPrintable(repository.errorString()));
            QVERIFY2(repository.save(a), qPrintable(repository.errorString()));
            QVERIFY(!a.id.isEmpty());
            QVERIFY(a.id != b.id);
        }
        m_db = std::make_unique<Database>();
        QVERIFY2(m_db->open(m_file), qPrintable(m_db->errorString()));
        const auto houses = HouseRepository(*m_db).all();
        QVERIFY(houses);
        QCOMPARE(houses->size(), 2);
        QCOMPARE(houses->at(0).name, u"altbau"_s);
        QCOMPARE(houses->at(1).name, u"Müllerstraße"_s);
        QCOMPARE(houses->at(1).postalCode, u"01067"_s);
    }

    void houseCanBeChanged()
    {
        HouseRepository repository(*m_db);
        House house{{}, u"Alt"_s, {}, {}, {}};
        QVERIFY(repository.save(house));
        const QString id = house.id;
        house.name = u"Neu"_s;
        QVERIFY(repository.save(house));
        const auto houses = repository.all();
        QCOMPARE(houses->size(), 1);
        QCOMPARE(houses->at(0).id, id);
        QCOMPARE(houses->at(0).name, u"Neu"_s);
    }

    void emptyNameIsRejected()
    {
        HouseRepository repository(*m_db);
        House house{{}, u"   "_s, {}, {}, {}};
        QVERIFY(!repository.save(house));
        QVERIFY(!repository.errorString().isEmpty());
        QCOMPARE(repository.all()->size(), 0);
    }

    void removingHouseRemovesEverythingBelow()
    {
        HouseRepository houses(*m_db);
        const QString keep = addApartment(u"Bleibt"_s, u"EG"_s);
        const QString gone = addApartment(u"Weg"_s, u"EG"_s);
        QVERIFY(addTenancy(keep, u"A"_s, {2020, 1, 1}));
        QVERIFY(addTenancy(gone, u"B"_s, {2020, 1, 1}));
        const auto before = houses.all();
        QCOMPARE(before->at(1).name, u"Weg"_s);
        QCOMPARE(before->at(1).apartmentCount, 1);
        QCOMPARE(before->at(1).tenancyCount, 1);

        QVERIFY(houses.remove(before->at(1).id));
        QCOMPARE(houses.all()->size(), 1);
        QCOMPARE(rows(u"apartment"_s), 1);
        QCOMPARE(rows(u"tenancy"_s), 1);
        QCOMPARE(TenancyRepository(*m_db).ofApartment(keep)->size(), 1);
    }

    void apartmentsAreSortedNaturally()
    {
        const QString first = addApartment(u"Haus"_s, u"Wohnung 10"_s);
        QVERIFY(!first.isEmpty());
        ApartmentRepository repository(*m_db);
        const QString houseId = HouseRepository(*m_db).all()->at(0).id;
        Apartment second{{}, houseId, u"Wohnung 2"_s, 7250};
        QVERIFY(repository.save(second));
        const auto apartments = repository.ofHouse(houseId, {2024, 1, 1});
        QCOMPARE(apartments->size(), 2);
        QCOMPARE(apartments->at(0).name, u"Wohnung 2"_s);
        QCOMPARE(apartments->at(0).areaCenti, std::optional<int>(7250));
        QCOMPARE(apartments->at(1).areaCenti, std::optional<int>());
        QCOMPARE(repository.find(second.id, {2024, 1, 1})->houseId, houseId);
        QVERIFY(!repository.find(u"fehlt"_s, {2024, 1, 1}));
    }

    void currentTenantDependsOnDate()
    {
        const QString apartment = addApartment(u"Haus"_s, u"EG"_s);
        QVERIFY(addTenancy(apartment, u"Alt"_s, {2020, 1, 1}, QDate(2024, 3, 31)));
        QVERIFY(addTenancy(apartment, u"Neu"_s, {2024, 5, 1}));
        const QString houseId = HouseRepository(*m_db).all()->at(0).id;
        const auto tenantOn = [&](const QDate &day) {
            return ApartmentRepository(*m_db).ofHouse(houseId, day)->at(0).currentTenant;
        };
        QCOMPARE(tenantOn({2019, 12, 31}), QString());
        QCOMPARE(tenantOn({2020, 1, 1}), u"Alt"_s);
        QCOMPARE(tenantOn({2024, 3, 31}), u"Alt"_s);
        QCOMPARE(tenantOn({2024, 4, 1}), QString());
        QCOMPARE(tenantOn({2024, 5, 1}), u"Neu"_s);

        QVERIFY(!addApartment(u"Haus 2"_s, u"leer"_s).isEmpty());
        ApartmentRepository repository(*m_db);
        QCOMPARE(repository.vacantCount({2024, 3, 31}), std::optional(1));
        QCOMPARE(repository.vacantCount({2024, 4, 1}), std::optional(2));
    }

    void overlappingTenanciesAreRejected()
    {
        const QString apartment = addApartment(u"Haus"_s, u"EG"_s);
        QVERIFY(addTenancy(apartment, u"Mitte"_s, {2022, 1, 1}, QDate(2022, 12, 31)));

        QVERIFY(!addTenancy(apartment, u"X"_s, {2022, 12, 31}));
        QVERIFY(!addTenancy(apartment, u"X"_s, {2021, 1, 1}, QDate(2022, 1, 1)));
        QVERIFY(!addTenancy(apartment, u"X"_s, {2021, 1, 1}));
        QVERIFY(!addTenancy(apartment, u"X"_s, {2022, 5, 1}, QDate(2022, 5, 2)));

        // Nahtloser Wechsel davor und danach ist erlaubt.
        QVERIFY(addTenancy(apartment, u"Davor"_s, {2021, 1, 1}, QDate(2021, 12, 31)));
        QVERIFY(addTenancy(apartment, u"Danach"_s, {2023, 1, 1}));
        QVERIFY(!addTenancy(apartment, u"X"_s, {2030, 1, 1}));
        QCOMPARE(rows(u"tenancy"_s), 3);

        // Eine andere Wohnung ist nicht betroffen.
        QVERIFY(addTenancy(addApartment(u"Haus 2"_s, u"EG"_s), u"Y"_s, {2022, 1, 1}));
    }

    void tenancyCanBeEnded()
    {
        const QString apartment = addApartment(u"Haus"_s, u"EG"_s);
        QVERIFY(addTenancy(apartment, u"A"_s, {2020, 1, 1}));
        TenancyRepository repository(*m_db);
        Tenancy tenancy = repository.ofApartment(apartment)->at(0);

        tenancy.end = QDate(2019, 12, 31);
        QVERIFY(!repository.save(tenancy));
        tenancy.end = QDate(2024, 6, 30);
        QVERIFY2(repository.save(tenancy), qPrintable(repository.errorString()));
        QCOMPARE(repository.ofApartment(apartment)->at(0).end, std::optional(QDate(2024, 6, 30)));
        QCOMPARE(rows(u"tenancy"_s), 1);
    }

    void dataOfFirstVersionIsKept()
    {
        const QString file = m_dir->filePath(u"v1.sqlite"_s);
        {
            QSqlDatabase old = QSqlDatabase::addDatabase(u"QSQLITE"_s, u"v1"_s);
            old.setDatabaseName(file);
            QVERIFY(old.open());
            QSqlQuery query(old);
            QVERIFY(query.exec(u"CREATE TABLE house (id TEXT PRIMARY KEY NOT NULL, name TEXT NOT "
                               "NULL, street TEXT NOT NULL DEFAULT '', postal_code TEXT NOT NULL "
                               "DEFAULT '', city TEXT NOT NULL DEFAULT '')"_s));
            QVERIFY(query.exec(u"INSERT INTO house (id, name) VALUES ('1', 'Bestand')"_s));
            QVERIFY(query.exec(u"PRAGMA user_version = 1"_s));
        }
        QSqlDatabase::removeDatabase(u"v1"_s);

        Database database;
        QVERIFY2(database.open(file), qPrintable(database.errorString()));
        QCOMPARE(HouseRepository(database).all()->at(0).name, u"Bestand"_s);
        ApartmentRepository apartments(database);
        Apartment apartment{{}, u"1"_s, u"EG"_s, {}};
        QVERIFY2(apartments.save(apartment), qPrintable(apartments.errorString()));
    }

    void newerFileIsRejected()
    {
        QSqlQuery query(m_db->connection());
        QVERIFY(query.exec(u"PRAGMA user_version = 9999"_s));
        query.finish();
        m_db = std::make_unique<Database>();
        QVERIFY(!m_db->open(m_file));
        QVERIFY(!m_db->errorString().isEmpty());
    }

    void parseDate()
    {
        QCOMPARE(Format::parseDate(u" 1.4.2024 "_s), std::optional(QDate(2024, 4, 1)));
        QCOMPARE(Format::parseDate(u"29.02.2024"_s), std::optional(QDate(2024, 2, 29)));
        for (const QString &bad : {u""_s, u"29.02.2023"_s, u"1.4.24"_s, u"2024-04-01"_s, u"1.4."_s})
            QVERIFY2(!Format::parseDate(bad), qPrintable(bad));
        QCOMPARE(Format::date({2024, 4, 1}), u"01.04.2024"_s);
    }

    void parseMonth()
    {
        QCOMPARE(Format::parseMonth(u"11.2026"_s), std::optional(QDate(2026, 11, 1)));
        QCOMPARE(Format::parseMonth(u" 1.2026 "_s), std::optional(QDate(2026, 1, 1)));
        for (const QString &bad : {u""_s, u"13.2026"_s, u"2026"_s, u"01.11.2026"_s, u"11.26"_s})
            QVERIFY2(!Format::parseMonth(bad), qPrintable(bad));
        QCOMPARE(Format::month(QDate(2026, 1, 31)), u"01.2026"_s);
    }

    void parseArea()
    {
        QCOMPARE(Format::parseArea(u"72,5"_s), std::optional(7250));
        QCOMPARE(Format::parseArea(u"72.05 m²"_s), std::optional(7205));
        QCOMPARE(Format::parseArea(u"80"_s), std::optional(8000));
        for (const QString &bad : {u""_s, u"0"_s, u"-5"_s, u"72,555"_s, u"1.200"_s, u"groß"_s})
            QVERIFY2(!Format::parseArea(bad), qPrintable(bad));
        QCOMPARE(Format::area(7205), u"72,05"_s);
    }

    void parseMoney()
    {
        QCOMPARE(Format::parseMoney(u"1.234,56"_s), std::optional<qint64>(123456));
        QCOMPARE(Format::parseMoney(u"1234.5 €"_s), std::optional<qint64>(123450));
        QCOMPARE(Format::parseMoney(u"1.000"_s), std::optional<qint64>(100000));
        QCOMPARE(Format::parseMoney(u"0"_s), std::optional<qint64>(0));
        for (const QString &bad : {u""_s, u"-5"_s, u"1,234"_s, u"1.23,45"_s, u"viel"_s})
            QVERIFY2(!Format::parseMoney(bad), qPrintable(bad));
        for (const qint64 cents : {0LL, 5LL, 123456LL, 100000000LL})
            QCOMPARE(Format::parseMoney(Format::money(cents)), std::optional(cents));
        QCOMPARE(Format::money(580404), u"5.804,04"_s);
    }

    void parseVolume()
    {
        QCOMPARE(Format::parseVolume(u"2,2"_s), std::optional<qint64>(2200));
        QCOMPARE(Format::parseVolume(u"397 m³"_s), std::optional<qint64>(397000));
        for (const QString &bad : {u""_s, u"1.234"_s, u"1,2345"_s, u"-1"_s})
            QVERIFY2(!Format::parseVolume(bad), qPrintable(bad));
        QCOMPARE(Format::volume(2200), u"2,2"_s);
        QCOMPARE(Format::volume(397000), u"397"_s);
        QCOMPARE(Format::volume(45), u"0,045"_s);
    }

    void parseIban()
    {
        QCOMPARE(Format::parseIban(u"de89 3704 0044 0532 0130 00"_s),
                 std::optional(u"DE89370400440532013000"_s));
        QCOMPARE(Format::iban(u"DE89370400440532013000"_s), u"DE89 3704 0044 0532 0130 00"_s);
        QVERIFY(Format::parseIban(u"GB82 WEST 1234 5698 7654 32"_s));
        // Vertauschte Ziffern, fehlende Ziffer, kein Land.
        for (const QString &bad : {u"DE89 3704 0044 0532 0310 00"_s, u"DE89 3704 0044 0532 0130 0"_s,
                                   u"3704 0044 0532 0130 00"_s, u""_s})
            QVERIFY2(!Format::parseIban(bad), qPrintable(bad));
    }

    void landlordIsStoredOnce()
    {
        LandlordRepository repository(*m_db);
        QVERIFY(repository.load()->name.isEmpty());
        QVERIFY(!repository.save({}));
        Landlord landlord;
        landlord.name = u"Erika Beispiel"_s;
        QVERIFY2(repository.save(landlord), qPrintable(repository.errorString()));
        QVERIFY(repository.load()->letter.qrCode);
        QCOMPARE(repository.load()->letter.paymentDays, 14);
        landlord.city = u"Musterstadt"_s;
        landlord.letter = {true, false, true, 30};
        QVERIFY2(repository.save(landlord), qPrintable(repository.errorString()));
        QCOMPARE(repository.load()->city, u"Musterstadt"_s);
        QVERIFY(repository.load()->letter.classic);
        QVERIFY(!repository.load()->letter.qrCode);
        QVERIFY(repository.load()->letter.explanation);
        QCOMPARE(repository.load()->letter.paymentDays, 30);
        QCOMPARE(rows(u"landlord"_s), 1);
    }

    void postalAddressIsStoredCompletely()
    {
        const QString apartment = addApartment(u"Haus"_s, u"EG"_s);
        TenancyRepository repository(*m_db);
        Tenancy tenancy{{}, apartment, u"A"_s, {2020, 1, 1}, {}};
        tenancy.salutation = u"Frau"_s;
        tenancy.street = u"Neuer Weg 2"_s;
        QVERIFY(!repository.save(tenancy)); // ohne Ort
        tenancy.town = u"54321 Neustadt"_s;
        QVERIFY2(repository.save(tenancy), qPrintable(repository.errorString()));
        const Tenancy stored = repository.ofApartment(apartment)->at(0);
        QCOMPARE(stored.salutation, u"Frau"_s);
        QCOMPARE(stored.street, u"Neuer Weg 2"_s);
        QCOMPARE(stored.town, u"54321 Neustadt"_s);
    }

    void statementIsStoredCompletely()
    {
        const QString apartment = addApartment(u"Haus"_s, u"EG"_s);
        QVERIFY(addTenancy(apartment, u"A"_s, {2020, 1, 1}));
        const QString tenancy = TenancyRepository(*m_db).ofApartment(apartment)->at(0).id;
        StatementRepository repository(*m_db);
        Statement statement;
        statement.houseId = HouseRepository(*m_db).all()->at(0).id;
        statement.year = 2025;
        statement.costs = {{u"Wasser"_s, CostKey::Water, 96356, true}, {u"Müll"_s, CostKey::Persons, {}}};
        statement.tenants.insert(tenancy, {20991, {}, 16000, 0});
        QVERIFY2(repository.save(statement), qPrintable(repository.errorString()));

        const auto stored = repository.find(statement.id);
        QVERIFY2(stored, qPrintable(repository.errorString()));
        QCOMPARE(stored->year, 2025);
        QVERIFY(stored->costs.at(0).isWater);
        QVERIFY(!stored->costs.at(1).isWater);
        QCOMPARE(stored->costs.size(), 2);
        QCOMPARE(stored->costs.at(0).amountCents, std::optional<qint64>(96356));
        QVERIFY(stored->costs.at(1).key == CostKey::Persons);
        QVERIFY(!stored->costs.at(1).amountCents);
        QCOMPARE(stored->tenants.value(tenancy).heatingCents, std::optional<qint64>(20991));
        QVERIFY(!stored->tenants.value(tenancy).waterMilli);
        QCOMPARE(stored->tenants.value(tenancy).operatingPrepaidCents, std::optional<qint64>(16000));
        QCOMPARE(stored->tenants.value(tenancy).heatingPrepaidCents, std::optional<qint64>(0));

        // Ein Jahr gibt es pro Haus nur einmal, Ändern bleibt möglich.
        Statement twice = statement;
        twice.id.clear();
        QVERIFY(!repository.save(twice));
        statement.costs.removeLast();
        QVERIFY2(repository.save(statement), qPrintable(repository.errorString()));
        QCOMPARE(rows(u"cost"_s), 1);

        // Ein Fehler mittendrin lässt die gespeicherte Abrechnung unverändert.
        Statement broken = statement;
        broken.year = 2024;
        broken.tenants.insert(u"fehlt"_s, {});
        QVERIFY(!repository.save(broken));
        QCOMPARE(repository.find(statement.id)->year, 2025);
        QCOMPARE(rows(u"cost"_s), 1);

        QVERIFY(HouseRepository(*m_db).remove(statement.houseId));
        QCOMPARE(rows(u"statement"_s), 0);
        QCOMPARE(rows(u"cost"_s), 0);
        QCOMPARE(rows(u"tenant_values"_s), 0);
    }

    // Nachgerechnet wird die Beispielabrechnung des Auftraggebers: 8 Wohnungen mit 600 m²,
    // 11 Personen, der Mieter wohnt vom 01.01. bis 28.02.2025 in 80 m².
    void exampleStatementIsReproduced()
    {
        QList<Apartment> apartments{{u"a0"_s, {}, u"OG re."_s, 8000}};
        QList<Tenancy> tenancies{{u"t0"_s, u"a0"_s, u"Alt"_s, {2020, 1, 1}, QDate(2025, 2, 28), 1},
                                 {u"neu"_s, u"a0"_s, u"Neu"_s, {2025, 3, 1}, {}, 1}};
        Statement statement = exampleStatement();
        statement.tenants.insert(u"t0"_s, {20991, 2200, 16000, 15000});
        statement.tenants.insert(u"neu"_s, {0, 394800, 100000000, 0});
        const QList<int> areas{8000, 8000, 8000, 7000, 7000, 7000, 7000};
        const QList<int> persons{2, 2, 2, 1, 1, 1, 1};
        for (int i = 0; i < areas.size(); ++i) {
            const QString id = QString::number(i + 1);
            apartments.append({u"a"_s + id, {}, id, areas.at(i)});
            tenancies.append({u"t"_s + id, u"a"_s + id, id, {2020, 1, 1}, {}, persons.at(i)});
            statement.tenants.insert(u"t"_s + id, {0, 0, 0, 0});
        }

        const Billing::Result result = Billing::calculate(statement, apartments, tenancies);
        QCOMPARE(result.problems, QStringList());
        QCOMPARE(result.shares.size(), 9);
        QCOMPARE(result.days, 365);
        const Billing::Share &share = result.shares.at(0);
        QCOMPARE(share.days, 59);
        QCOMPARE(share.lines.at(2).total, 60000);
        QCOMPARE(share.lines.at(5).share, 59);
        QCOMPARE(share.lines.at(5).total, 4015);
        QList<qint64> amounts;
        for (const Billing::Line &line : share.lines)
            amounts << line.amountCents;
        QCOMPARE(amounts,
                 (QList<qint64>{2021, 20991, 172, 317, 534, 2187, 565, 1695, 2319, 7568}));
        QCOMPARE(share.sumCents, 38369);
        QCOMPARE(share.balanceCents(), std::optional<qint64>(7369)); // Nachzahlung im Beispiel
        QCOMPARE(result.shares.at(1).balanceCents(),
                 std::optional(result.shares.at(1).sumCents - 100000000)); // Guthaben
        QVERIFY(share.complete);
        QCOMPARE(result.totalCents, 1560900);
    }

    void vacancyStaysWithLandlord()
    {
        const QList<Apartment> apartments{{u"a"_s, {}, u"A"_s, 5000}, {u"b"_s, {}, u"B"_s, 5000}};
        const QList<Tenancy> tenancies{
            {u"t"_s, u"a"_s, u"T"_s, {2024, 1, 1}, {}},
            {u"vorher"_s, u"b"_s, u"V"_s, {2020, 1, 1}, QDate(2023, 12, 31)}};
        Statement statement;
        statement.year = 2024;
        statement.costs = {{u"Garten"_s, CostKey::Unit, 10000}, {u"Steuer"_s, CostKey::Area, 10000}};
        const Billing::Result result = Billing::calculate(statement, apartments, tenancies);
        QCOMPARE(result.shares.size(), 1);
        QCOMPARE(result.days, 366);
        QCOMPARE(result.distributedCents, 10000);
        QCOMPARE(result.totalCents, 20000);
    }

    void missingValuesAreNamed()
    {
        const QList<Apartment> apartments{{u"a"_s, {}, u"EG"_s, {}}};
        QList<Tenancy> tenancies{{u"t"_s, u"a"_s, u"Muster"_s, {2020, 1, 1}, {}}};
        Statement statement = exampleStatement();
        statement.costs[0].amountCents.reset();
        Billing::Result result = Billing::calculate(statement, apartments, tenancies);
        QCOMPARE(result.problems,
                 (QStringList{u"Betrag fehlt: Gartenarbeiten"_s, u"Heizkosten fehlen: Muster"_s,
                              u"Wohnfläche fehlt: EG"_s, u"Wasserverbrauch fehlt: Muster"_s,
                              u"Personenzahl fehlt: Muster"_s, u"Vorauszahlung fehlt: Muster"_s}));
        QVERIFY(!result.shares.at(0).balanceCents());
        QVERIFY(!result.shares.at(0).complete);
        QCOMPARE(result.shares.at(0).sumCents, 0);

        // Alle Betroffenen auf einmal, damit niemand Lücke für Lücke suchen muss.
        tenancies.append({u"u"_s, u"a"_s, u"Zweiter"_s, {2025, 3, 1}, {}});
        tenancies[0].end = QDate(2025, 2, 28);
        result = Billing::calculate(statement, apartments, tenancies);
        QVERIFY(result.problems.contains(u"Personenzahl fehlt: Muster, Zweiter"_s));

        // Mehr verteilt als vorhanden ist fast immer ein Tippfehler.
        statement.tenants.insert(u"t"_s, {999999, 2000});
        result = Billing::calculate(statement, apartments, tenancies);
        QCOMPARE(result.problems.filter(u"zusammen höher"_s).size(), 1);
    }

    void personChangesCountByDay()
    {
        const QList<Apartment> apartments{{u"a"_s, {}, u"A"_s, 5000}, {u"b"_s, {}, u"B"_s, 5000},
                                          {u"c"_s, {}, u"Leer"_s, 5000}};
        // Ab 15.06. drei statt zwei Personen: 165 Tage zu zweit, 200 Tage zu dritt.
        // Änderungen aus anderen Jahren zählen nur mit ihrem Stand.
        QList<Tenancy> tenancies{
            {u"t"_s, u"a"_s, u"T"_s, {2020, 1, 1}, {}, 1,
             {{{2023, 5, 1}, 2}, {{2025, 6, 15}, 3}, {{2026, 1, 1}, 9}}},
            {u"u"_s, u"b"_s, u"U"_s, {2020, 1, 1}, {}, 1}};
        Statement statement;
        statement.year = 2025;
        statement.costs = {{u"Wasser"_s, CostKey::Persons, 129500}};
        Billing::Result result = Billing::calculate(statement, apartments, tenancies);
        QCOMPARE(result.shares.at(0).spans.size(), 2);
        QCOMPARE(result.shares.at(0).spans.at(0).days, 165);
        QCOMPARE(result.shares.at(0).spans.at(1).days, 200);
        QCOMPARE(result.shares.at(0).lines.at(0).share, 930);
        QCOMPARE(result.shares.at(0).lines.at(0).total, 1295);
        QCOMPARE(result.shares.at(0).sumCents, 93000);
        // Die leere Wohnung zählt nicht: Die Mieter tragen zusammen alles.
        QCOMPARE(result.distributedCents, result.totalCents);

        // Dasselbe Haus mit Wasserzählern.
        statement.costs[0].key = CostKey::Water;
        statement.tenants = {{u"t"_s, {{}, 60000, 0, 0}}, {u"u"_s, {{}, 40000, 0, 0}}};
        result = Billing::calculate(statement, apartments, tenancies);
        QCOMPARE(result.problems, QStringList());
        QCOMPARE(result.shares.at(0).sumCents, 77700);
        QCOMPARE(result.shares.at(1).sumCents, 51800);

        // Änderung genau am 1. Januar: kein Rest aus dem alten Jahr.
        statement.year = 2026;
        result = Billing::calculate(statement, apartments, tenancies);
        QCOMPARE(result.shares.at(0).spans.size(), 1);
        QCOMPARE(result.shares.at(0).spans.at(0).persons, 9);
    }

    void monthlyPaymentsAddUpToTheYear()
    {
        Tenancy tenancy{{}, {}, u"A"_s, {2025, 1, 1}, QDate(2025, 3, 31)};
        QVERIFY(!Billing::agreedPrepaid(tenancy, 2025)); // nichts eingetragen
        // Drei Monate mit je 65 € und 70 €.
        tenancy.payments = {{{}, 61000, {}, 13500, 7000}};
        QCOMPARE(Billing::agreedPrepaid(tenancy, 2025)->operatingCents, 19500);
        QCOMPARE(Billing::agreedPrepaid(tenancy, 2025)->heatingCents, 21000);
        QVERIFY(!Billing::agreedPrepaid(tenancy, 2024));
        QVERIFY(!Billing::agreedPrepaid(tenancy, 2026));

        // Angefangene Monate zählen voll, Änderungen ab ihrem Monat.
        tenancy.start = QDate(2024, 3, 20);
        tenancy.end.reset();
        tenancy.payments = {{{}, {}, {}, 10000, 4000}, {{2025, 11, 1}, {}, {}, 12000, 5000}};
        QCOMPARE(Billing::agreedPrepaid(tenancy, 2024)->heatingCents, 40000);
        QCOMPARE(Billing::agreedPrepaid(tenancy, 2025)->heatingCents, 50000);
        QCOMPARE(Billing::agreedPrepaid(tenancy, 2025)->operatingCents, 10 * 6000 + 2 * 7000);
        QCOMPARE(Billing::agreedPrepaid(tenancy, 2026)->heatingCents, 60000);

        // Ohne Aufteilung oder mit einer Lücke lässt sich nichts berechnen.
        tenancy.payments[0].heatingCents.reset();
        QVERIFY(!Billing::agreedPrepaid(tenancy, 2025));
        QVERIFY(Billing::agreedPrepaid(tenancy, 2026));
        tenancy.payments.removeFirst();
        QVERIFY(!Billing::agreedPrepaid(tenancy, 2025));
        tenancy.payments = {{{}, 50000, {}, 0, {}}};
        QCOMPARE(Billing::agreedPrepaid(tenancy, 2025)->operatingCents, 0);
    }

    void paymentsAreStoredAndChecked()
    {
        const QString apartment = addApartment(u"Haus"_s, u"EG"_s);
        TenancyRepository repository(*m_db);
        Tenancy tenancy{{}, apartment, u"A"_s, {2024, 5, 15}, QDate(2026, 12, 31)};
        tenancy.payments = {{{2026, 11, 1}, 64000, 3500, 18500, {}}, {{}, 61000, {}, 18500, 8000}};
        QVERIFY2(repository.save(tenancy), qPrintable(repository.errorString()));
        QVERIFY2(repository.save(tenancy), qPrintable(repository.errorString()));
        QCOMPARE(rows(u"payment"_s), 2);

        const Tenancy stored = repository.ofApartment(apartment)->at(0);
        QVERIFY(!stored.payments.at(0).from.isValid());
        QCOMPARE(stored.payments.at(0).heatingCents, std::optional<qint64>(8000));
        QVERIFY(!stored.payments.at(0).garageCents);
        QCOMPARE(stored.payments.at(1).from, QDate(2026, 11, 1));
        QCOMPARE(stored.paymentAt({2026, 10, 31})->totalCents(), 79500);
        QCOMPARE(stored.paymentAt({2026, 11, 1})->totalCents(), 86000);

        const auto rejects = [&](const QList<Payment> &payments) {
            Tenancy changed = tenancy;
            changed.payments = payments;
            return !repository.save(changed) && !repository.errorString().isEmpty();
        };
        QVERIFY(rejects({{{2024, 5, 1}, 1}}));  // Einzugsmonat
        QVERIFY(rejects({{{2027, 1, 1}, 1}}));  // nach dem Auszug
        QVERIFY(rejects({{{2025, 1, 1}, 1}, {{2025, 1, 1}, 2}}));
        QVERIFY(rejects({{{2025, 1, 1}}}));      // ohne Beträge
        QVERIFY(rejects({{{}, {}, {}, {}, 1}})); // Heizkosten ohne Nebenkosten
        QVERIFY(rejects({{{}, {}, {}, 1, 2}}));
        QCOMPARE(rows(u"payment"_s), 2);

        QVERIFY(repository.remove(tenancy.id));
        QCOMPARE(rows(u"payment"_s), 0);
    }

    void deviationsStayListedWhenCleared()
    {
        const QString apartment = addApartment(u"Haus"_s, u"EG"_s);
        TenancyRepository tenancies(*m_db);
        StatementRepository statements(*m_db);
        DeviationRepository repository(*m_db);
        Tenancy tenancy{{}, apartment, u"A"_s, {2020, 1, 1}, {}};
        QVERIFY(tenancies.save(tenancy));
        Statement statement;
        statement.houseId = HouseRepository(*m_db).all()->at(0).id;
        statement.year = 2025;
        statement.tenants.insert(tenancy.id, {{}, {}, 88000, {}});
        QVERIFY2(statements.save(statement), qPrintable(statements.errorString()));
        QCOMPARE(repository.all()->size(), 0); // ohne Monatsbeträge keine Abweichung

        tenancy.payments = {{{}, 61000, {}, 14000, 6000}};
        QVERIFY(tenancies.save(tenancy));
        QList<Deviation> list = *repository.all();
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.at(0).agreed.operatingCents, 96000);
        QVERIFY(!list.at(0).heatingCents);
        QVERIFY(!list.at(0).cleared);

        QVERIFY(repository.setCleared(list.at(0), true));
        QCOMPARE(repository.all()->size(), 1);
        QVERIFY(repository.all()->at(0).cleared);
        // Übersteht das Speichern der Abrechnung, solange sich an den Beträgen nichts ändert.
        QVERIFY(statements.save(statement));
        QVERIFY(repository.all()->at(0).cleared);
        QVERIFY(repository.setCleared(list.at(0), false));
        QVERIFY(!repository.all()->at(0).cleared);

        // Ändert sich eine der beiden Seiten, ist wieder etwas zu prüfen.
        QVERIFY(repository.setCleared(list.at(0), true));
        statement.tenants[tenancy.id].operatingPrepaidCents = 80000;
        QVERIFY(statements.save(statement));
        QVERIFY(!repository.all()->at(0).cleared);
        QVERIFY(repository.setCleared(repository.all()->at(0), true));
        tenancy.payments[0].ancillaryCents = 14500;
        QVERIFY(tenancies.save(tenancy));
        QVERIFY(!repository.all()->at(0).cleared);

        // Passt der Betrag, verschwindet der Eintrag.
        statement.tenants[tenancy.id].operatingPrepaidCents = 102000;
        QVERIFY(statements.save(statement));
        QCOMPARE(repository.all()->size(), 0);
        QVERIFY(statements.remove(statement.id));
        QCOMPARE(rows(u"cleared_deviation"_s), 0);
    }

    void personChangesAreStoredAndChecked()
    {
        const QString apartment = addApartment(u"Haus"_s, u"EG"_s);
        TenancyRepository repository(*m_db);
        Tenancy tenancy{{}, apartment, u"A"_s, {2020, 1, 1}, QDate(2025, 12, 31), 2,
                        {{{2025, 6, 15}, 3}, {{2024, 1, 1}, 1}}};
        QVERIFY2(repository.save(tenancy), qPrintable(repository.errorString()));
        const Tenancy stored = repository.ofApartment(apartment)->at(0);
        QCOMPARE(stored.persons, std::optional(2));
        QCOMPARE(stored.changes.size(), 2);
        QCOMPARE(stored.changes.at(0).from, QDate(2024, 1, 1));
        QCOMPARE(stored.changes.at(1).persons, 3);

        const auto rejects = [&](const QList<PersonChange> &changes, std::optional<int> persons) {
            Tenancy bad = stored;
            bad.changes = changes;
            bad.persons = persons;
            return !repository.save(bad);
        };
        QVERIFY(rejects({{{2020, 1, 1}, 3}}, 2));                   // am Einzugstag
        QVERIFY(rejects({{{2026, 1, 1}, 3}}, 2));                   // nach dem Auszug
        QVERIFY(rejects({{{2024, 1, 1}, 3}, {{2024, 1, 1}, 4}}, 2)); // doppelt
        QVERIFY(rejects({{{2024, 1, 1}, 3}}, {}));                  // Einzug fehlt
        QCOMPARE(repository.ofApartment(apartment)->at(0).changes.size(), 2);

        QVERIFY(repository.remove(stored.id));
        QCOMPARE(rows(u"person_change"_s), 0);
    }

    // Version 3 speicherte die Personenzahl je Abrechnungsjahr.
    void yearlyPersonsBecomeChanges()
    {
        const QString apartment = addApartment(u"Haus"_s, u"EG"_s);
        QVERIFY(addTenancy(apartment, u"A"_s, {2020, 1, 1}));
        const QString id = TenancyRepository(*m_db).ofApartment(apartment)->at(0).id;
        const QString house = HouseRepository(*m_db).all()->at(0).id;
        {
            QSqlQuery query(m_db->connection());
            QStringList statements{u"DROP TABLE cleared_deviation"_s, u"DROP TABLE payment"_s,
                                   u"DROP TABLE person_change"_s,
                                   u"ALTER TABLE tenancy DROP COLUMN persons"_s,
                                   u"ALTER TABLE tenant_values ADD COLUMN persons INTEGER"_s,
                                   u"ALTER TABLE tenant_values DROP COLUMN operating_prepaid_cents"_s,
                                   u"ALTER TABLE tenant_values DROP COLUMN heating_prepaid_cents"_s,
                                   u"DROP TABLE landlord"_s,
                                   u"ALTER TABLE cost DROP COLUMN is_water"_s,
                                   u"ALTER TABLE statement ADD COLUMN water_milli INTEGER"_s,
                                   u"ALTER TABLE tenancy DROP COLUMN salutation"_s,
                                   u"ALTER TABLE tenancy DROP COLUMN street"_s,
                                   u"ALTER TABLE tenancy DROP COLUMN town"_s,
                                   u"PRAGMA user_version = 3"_s};
            const QList<std::pair<int, int>> years{{2023, 2}, {2024, 2}, {2025, 3}};
            for (const auto &[year, persons] : years) {
                statements << u"INSERT INTO statement (id, house_id, year) VALUES ('%1', '%2', %1)"_s
                                  .arg(year).arg(house)
                           << u"INSERT INTO tenant_values (statement_id, tenancy_id, persons,"
                              " heating_cents) VALUES ('%1', '%2', %3, 100)"_s
                                  .arg(year).arg(id).arg(persons);
            }
            for (const auto &[position, name] : {std::pair(0, u"Abwasser"_s), std::pair(1, u"Wasser"_s),
                                                 std::pair(2, u"Wasseruhr"_s)})
                statements << u"INSERT INTO cost (statement_id, position, name, cost_key)"
                              " VALUES ('2025', %1, '%2', 'persons')"_s.arg(position).arg(name);
            for (const QString &statement : std::as_const(statements))
                QVERIFY2(query.exec(statement), qPrintable(statement));
        }
        m_db = std::make_unique<Database>();
        QVERIFY2(m_db->open(m_file), qPrintable(m_db->errorString()));
        const Tenancy tenancy = TenancyRepository(*m_db).ofApartment(apartment)->at(0);
        QCOMPARE(tenancy.persons, std::optional(2));
        QCOMPARE(tenancy.changes.size(), 1);
        QCOMPARE(tenancy.changes.at(0).from, QDate(2025, 1, 1));
        QCOMPARE(tenancy.changes.at(0).persons, 3);
        const auto statement = StatementRepository(*m_db).find(u"2025"_s);
        QCOMPARE(statement->tenants.value(id).heatingCents, std::optional<qint64>(100));
        // Genau ein Posten wird als Wasser erkannt.
        QVERIFY(!statement->costs.at(0).isWater);
        QVERIFY(statement->costs.at(1).isWater);
        QVERIFY(!statement->costs.at(2).isWater);
    }

private:
    static Statement exampleStatement()
    {
        Statement statement;
        statement.year = 2025;
        statement.costs = {{u"Gartenarbeiten"_s, CostKey::Unit, 100000},
                           {u"Heizungskosten"_s, CostKey::Heating, 580404},
                           {u"Schornsteinfeger"_s, CostKey::Area, 7985},
                           {u"Rauchmelder Wartung"_s, CostKey::Area, 14726},
                           {u"Wasser"_s, CostKey::Water, 96356},
                           {u"Kanal-Gebühren"_s, CostKey::Persons, 148852},
                           {u"Allgemeinstrom"_s, CostKey::Persons, 38464},
                           {u"Müllbeseitigung"_s, CostKey::Persons, 115371},
                           {u"Grundsteuer"_s, CostKey::Area, 107608},
                           {u"Versicherung Brand"_s, CostKey::Area, 351134}};
        return statement;
    }

    QString addApartment(const QString &houseName, const QString &name)
    {
        House house{{}, houseName, {}, {}, {}};
        if (!HouseRepository(*m_db).save(house))
            return {};
        Apartment apartment{{}, house.id, name, {}};
        return ApartmentRepository(*m_db).save(apartment) ? apartment.id : QString();
    }

    bool addTenancy(const QString &apartmentId, const QString &tenant, const QDate &start,
                    std::optional<QDate> end = {})
    {
        Tenancy tenancy{{}, apartmentId, tenant, start, end};
        return TenancyRepository(*m_db).save(tenancy);
    }

    int rows(const QString &table)
    {
        QSqlQuery query(m_db->connection());
        return query.exec(u"SELECT count(*) FROM "_s + table) && query.next()
            ? query.value(0).toInt()
            : -1;
    }

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<Database> m_db;
    QString m_file;
};

QTEST_GUILESS_MAIN(TestCore)
#include "tst_core.moc"
