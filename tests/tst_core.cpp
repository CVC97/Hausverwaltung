#include "ApartmentRepository.h"
#include "Billing.h"
#include "Database.h"
#include "DeviationRepository.h"
#include "Format.h"
#include "HouseRepository.h"
#include "Income.h"
#include "LandlordRepository.h"
#include "StatementRepository.h"
#include "TenancyRepository.h"
#include "WaterRepository.h"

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
        QCOMPARE(houses->at(0).name, u"Müllerstraße"_s);
        QCOMPARE(houses->at(0).postalCode, u"01067"_s);
        QCOMPARE(houses->at(0).number, 1);
        QCOMPARE(houses->at(1).name, u"altbau"_s);
        QCOMPARE(houses->at(1).number, 2);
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

    void housesFollowNumberOrOwnOrder()
    {
        HouseRepository repository(*m_db);
        const auto order = [&] {
            QStringList names;
            const auto houses = *repository.all();
            for (const House &house : houses)
                names << u"%1 %2"_s.arg(QString::number(house.number), house.name);
            return names.join(u", "_s);
        };
        House a{{}, u"A"_s, {}, {}, {}};
        House b{{}, u"B"_s, {}, {}, {}, 5};
        House c{{}, u"C"_s, {}, {}, {}, 2};
        QVERIFY(repository.save(a) && repository.save(b) && repository.save(c));
        QCOMPARE(order(), u"1 A, 2 C, 5 B"_s);
        c.number = 5;
        QVERIFY(!repository.save(c));
        QCOMPARE(repository.errorString(), u"Die Nummer 5 hat schon das Haus „B“."_s);
        c.number = 6;
        QVERIFY(repository.save(c));
        QVERIFY(repository.numbering().setOrder({c.id, a.id, b.id}));
        QCOMPARE(order(), u"6 C, 1 A, 5 B"_s);
        QCOMPARE(repository.numbering().next(), std::optional(7));
        QVERIFY(repository.numbering().setOrder({}));
        QCOMPARE(order(), u"1 A, 5 B, 6 C"_s);
        QVERIFY(repository.numbering().setOrder({c.id, a.id, b.id}));
        QVERIFY(repository.numbering().renumber());
        QCOMPARE(order(), u"1 C, 2 A, 3 B"_s);
        QVERIFY(repository.numbering().setOrder({}));
        QCOMPARE(order(), u"1 C, 2 A, 3 B"_s);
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

    void apartmentsFollowNumberOrOwnOrder()
    {
        const QString first = addApartment(u"Haus"_s, u"EG"_s);
        QVERIFY(!first.isEmpty());
        ApartmentRepository repository(*m_db);
        const QString houseId = HouseRepository(*m_db).all()->at(0).id;
        const auto order = [&] {
            QStringList names;
            const auto apartments = *repository.ofHouse(houseId, {2024, 1, 1});
            for (const Apartment &apartment : apartments)
                names << u"%1 %2"_s.arg(QString::number(apartment.number), apartment.name);
            return names.join(u", "_s);
        };
        Apartment second{{}, houseId, u"OG"_s, 7250, 12};
        QVERIFY(repository.save(second));
        Apartment third{{}, houseId, u"Büro"_s, {}};
        QVERIFY(repository.save(third));
        QCOMPARE(third.number, 13);
        QCOMPARE(order(), u"1 EG, 12 OG, 13 Büro"_s);
        QCOMPARE(repository.find(second.id, {2024, 1, 1})->houseId, houseId);
        QCOMPARE(repository.find(second.id, {2024, 1, 1})->areaCenti, std::optional<int>(7250));
        QVERIFY(!repository.find(u"fehlt"_s, {2024, 1, 1}));

        // Eine Nummer gibt es im Haus nur einmal, in einem anderen Haus darf sie vorkommen.
        third.number = 12;
        QVERIFY(!repository.save(third));
        QVERIFY(repository.errorString().contains(u"OG"_s));
        third.number = 0;
        QVERIFY(!repository.save(third));
        third.number = 2;
        QVERIFY(repository.save(third));
        QCOMPARE(order(), u"1 EG, 2 Büro, 12 OG"_s);
        const QString other = addApartment(u"Haus 2"_s, u"EG"_s);
        QCOMPARE(repository.find(other, {2024, 1, 1})->number, 1);

        // Verschieben ändert die Nummern nicht, Neues kommt ans Ende.
        QVERIFY(repository.numbering(houseId).setOrder({second.id, first, third.id}));
        QCOMPARE(order(), u"12 OG, 1 EG, 2 Büro"_s);
        Apartment fourth{{}, houseId, u"DG"_s, {}, 5};
        QVERIFY(repository.save(fourth));
        QCOMPARE(order(), u"12 OG, 1 EG, 2 Büro, 5 DG"_s);
        QVERIFY(!repository.numbering(houseId).setOrder({first, other}));
        QCOMPARE(order(), u"12 OG, 1 EG, 2 Büro, 5 DG"_s);

        // Wieder nach Nummern, auch wenn man von Hand dorthin zurückschiebt.
        QVERIFY(repository.numbering(houseId).setOrder({first, third.id, fourth.id, second.id}));
        fourth.number = 20;
        QVERIFY(repository.save(fourth));
        QCOMPARE(order(), u"1 EG, 2 Büro, 12 OG, 20 DG"_s);
        QVERIFY(repository.numbering(houseId).setOrder({second.id, first, third.id, fourth.id}));
        QVERIFY(repository.numbering(houseId).setOrder({}));
        QCOMPARE(order(), u"1 EG, 2 Büro, 12 OG, 20 DG"_s);
    }

    void renumberingAffectsOneHouse()
    {
        const QString first = addApartment(u"Haus"_s, u"EG"_s);
        const QString other = addApartment(u"Haus 2"_s, u"EG"_s);
        ApartmentRepository repository(*m_db);
        const QDate day(2024, 1, 1);
        const QString houseId = repository.find(first, day)->houseId;
        Apartment second{{}, houseId, u"OG"_s, {}, 15};
        QVERIFY(repository.save(second));
        Apartment changed = *repository.find(other, day);
        changed.number = 7;
        QVERIFY(repository.save(changed));
        Numbering numbering = repository.numbering(houseId);
        QVERIFY(numbering.setOrder({second.id, first}));
        QVERIFY2(numbering.renumber(), qPrintable(numbering.errorString()));
        QCOMPARE(repository.find(second.id, day)->number, 1);
        QCOMPARE(repository.find(first, day)->number, 2);
        QCOMPARE(repository.find(other, day)->number, 7);
    }

    // Version 10 kannte keine Nummern und sortierte nach dem Namen.
    void olderVersionGetsNumbers()
    {
        QVERIFY(!addApartment(u"Haus"_s, u"Wohnung 10"_s).isEmpty());
        const QString house = HouseRepository(*m_db).all()->at(0).id;
        {
            QSqlQuery query(m_db->connection());
            for (const QString &statement :
                 {u"DROP INDEX house_number"_s, u"ALTER TABLE house DROP COLUMN number"_s,
                  u"ALTER TABLE house DROP COLUMN position"_s,
                  u"INSERT INTO house (id, name) VALUES ('z', 'Haus 10'), ('y', 'Haus 9')"_s,
                  u"DROP INDEX apartment_number"_s, u"ALTER TABLE apartment DROP COLUMN number"_s,
                  u"ALTER TABLE apartment DROP COLUMN position"_s,
                  u"INSERT INTO apartment (id, house_id, name) VALUES ('a', '%1', 'Wohnung 2'),"
                  u" ('b', '%1', '2. OG'), ('c', '%1', '1. OG rechts'), ('d', '%1', '1. OG links'),"
                  u" ('e', '%1', 'EG'), ('f', '%1', 'EG')"_s.arg(house),
                  u"DROP TABLE vacancy_value"_s, u"DROP TABLE main_meter"_s,
                  u"ALTER TABLE apartment DROP COLUMN vacant_since"_s,
                  u"ALTER TABLE tenancy DROP COLUMN title"_s,
                  u"PRAGMA user_version = 10"_s})
                QVERIFY2(query.exec(statement), qPrintable(statement));
        }
        m_db = std::make_unique<Database>();
        QVERIFY2(m_db->open(m_file), qPrintable(m_db->errorString()));
        const auto houses = *HouseRepository(*m_db).all();
        QCOMPARE(houses.size(), 3);
        QCOMPARE(houses.at(1).name, u"Haus 9"_s);
        QCOMPARE(houses.at(2).name, u"Haus 10"_s);
        QCOMPARE(houses.at(2).number, 3);
        QStringList names;
        const auto apartments = *ApartmentRepository(*m_db).ofHouse(house, {2024, 1, 1});
        for (const Apartment &apartment : apartments)
            names << u"%1 %2"_s.arg(QString::number(apartment.number), apartment.name);
        QCOMPARE(names, QStringList({u"1 1. OG links"_s, u"2 1. OG rechts"_s, u"3 2. OG"_s,
                                     u"4 EG"_s, u"5 EG"_s, u"6 Wohnung 2"_s, u"7 Wohnung 10"_s}));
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
                               u"NULL, street TEXT NOT NULL DEFAULT '', postal_code TEXT NOT NULL "
                               u"DEFAULT '', city TEXT NOT NULL DEFAULT '')"_s));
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
        QCOMPARE(Format::money(640275), u"6.402,75"_s);
        QCOMPARE(Format::shortMoney(27000000), u"270.000"_s);
        QCOMPARE(Format::shortMoney(27000050), u"270.000,50"_s);
        QCOMPARE(Format::shortMoney(0), u"0"_s);
    }

    void parseVolume()
    {
        QCOMPARE(Format::parseVolume(u"8,5"_s), std::optional<qint64>(8500));
        QCOMPARE(Format::parseVolume(u"412 m³"_s), std::optional<qint64>(412000));
        for (const QString &bad : {u""_s, u"1.234"_s, u"1,2345"_s, u"-1"_s})
            QVERIFY2(!Format::parseVolume(bad), qPrintable(bad));
        QCOMPARE(Format::volume(8500), u"8,5"_s);
        QCOMPARE(Format::volume(412000), u"412"_s);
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
        tenancy.title = u"Prof. Dr."_s;
        tenancy.street = u"Neuer Weg 2"_s;
        QVERIFY(!repository.save(tenancy)); // ohne Ort
        tenancy.town = u"54321 Neustadt"_s;
        QVERIFY2(repository.save(tenancy), qPrintable(repository.errorString()));
        const Tenancy stored = repository.ofApartment(apartment)->at(0);
        QCOMPARE(stored.salutation, u"Frau"_s);
        QCOMPARE(stored.title, u"Prof. Dr."_s);
        Tenancy changed = stored;
        changed.title = u"Dr."_s;
        QVERIFY2(repository.save(changed), qPrintable(repository.errorString()));
        QCOMPARE(repository.ofApartment(apartment)->at(0).title, u"Dr."_s);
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
        statement.costs = {{u"Wasser"_s, CostKey::Water, 105300, true}, {u"Müll"_s, CostKey::Persons, {}}};
        statement.tenants.insert(tenancy, {27350, {}, 19500, 0});
        QVERIFY2(repository.save(statement), qPrintable(repository.errorString()));

        const auto stored = repository.find(statement.id);
        QVERIFY2(stored, qPrintable(repository.errorString()));
        QCOMPARE(stored->year, 2025);
        QVERIFY(stored->costs.at(0).isWater);
        QVERIFY(!stored->costs.at(1).isWater);
        QCOMPARE(stored->costs.size(), 2);
        QCOMPARE(stored->costs.at(0).amountCents, std::optional<qint64>(105300));
        QVERIFY(stored->costs.at(1).key == CostKey::Persons);
        QVERIFY(!stored->costs.at(1).amountCents);
        QCOMPARE(stored->tenants.value(tenancy).heatingCents, std::optional<qint64>(27350));
        QVERIFY(!stored->tenants.value(tenancy).waterMilli);
        QCOMPARE(stored->tenants.value(tenancy).operatingPrepaidCents, std::optional<qint64>(19500));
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

    void vacanciesAreTheGapsBetweenTenants()
    {
        const Tenancy a{u"a"_s, {}, u"A"_s, {2024, 3, 1}, QDate(2025, 3, 31)};
        const Tenancy b{u"b"_s, {}, u"B"_s, {2025, 5, 1}, QDate(2025, 8, 31)};
        const Tenancy c{u"c"_s, {}, u"C"_s, {2025, 9, 1}, QDate(2025, 11, 30)};
        const Tenancy d{u"d"_s, {}, u"D"_s, {2026, 2, 1}, {}};
        const auto text = [](const QList<Billing::Vacancy> &gaps) {
            QStringList parts;
            for (const Billing::Vacancy &gap : gaps)
                parts << gap.afterTenancyId + u":"_s + Format::date(gap.from) + u"-"_s
                        + (gap.to ? Format::date(*gap.to) : QString());
            return parts.join(u" "_s);
        };
        const auto inYear = [&](const QList<Tenancy> &tenancies, int year) {
            return text(Billing::vacancies(tenancies, {year, 1, 1}, QDate(year, 12, 31)));
        };
        const QList<Tenancy> all{d, b, a, c}; // die Reihenfolge ist egal
        QCOMPARE(inYear(all, 2025), u"a:01.04.2025-30.04.2025 c:01.12.2025-31.12.2025"_s);
        QCOMPARE(inYear(all, 2024), u":01.01.2024-29.02.2024"_s);
        QCOMPARE(inYear(all, 2026), u":01.01.2026-31.01.2026"_s);
        QCOMPARE(inYear(all, 2027), QString());
        QCOMPARE(inYear({}, 2025), u":01.01.2025-31.12.2025"_s);
        QCOMPARE(inYear({c}, 2026), u":01.01.2026-31.12.2026"_s);
        QCOMPARE(text(Billing::vacancies({a, b}, a.start)),
                 u"a:01.04.2025-30.04.2025 b:01.09.2025-"_s);
        QCOMPARE(text(Billing::vacancies({d}, d.start)), QString());
    }

    void vacancyHasItsOwnHeatingCosts()
    {
        const QString apartment = addApartment(u"Haus"_s, u"EG"_s);
        QVERIFY(addTenancy(apartment, u"A"_s, {2020, 1, 1}, QDate(2025, 2, 28)));
        QVERIFY(addTenancy(apartment, u"B"_s, {2025, 4, 1}, QDate(2025, 9, 30)));
        const QString house = HouseRepository(*m_db).all()->at(0).id;
        Apartment empty{{}, house, u"OG"_s, {}};
        QVERIFY(ApartmentRepository(*m_db).save(empty));
        auto tenancies = *TenancyRepository(*m_db).ofHouse(house);
        std::sort(tenancies.begin(), tenancies.end(),
                  [](const Tenancy &a, const Tenancy &b) { return a.start < b.start; });

        StatementRepository repository(*m_db);
        Statement statement;
        statement.houseId = house;
        statement.year = 2025;
        statement.costs = {{u"Heizung"_s, CostKey::Heating, 100000}};
        statement.tenants.insert(tenancies.at(0).id, {40000, {}, 0, 0});
        statement.tenants.insert(tenancies.at(1).id, {30000, {}, 0, 0});
        statement.vacancies.insert({apartment, tenancies.at(0).id}, 5000);
        statement.vacancies.insert({empty.id, {}}, 0);
        QVERIFY2(repository.save(statement, {{empty.id, {2025, 1, 1}}}),
                 qPrintable(repository.errorString()));
        statement = *repository.find(statement.id);
        QCOMPARE(statement.vacancies.size(), 2);
        const auto apartments = *ApartmentRepository(*m_db).ofHouse(house, {2025, 12, 31});

        // Jeder Leerstand einzeln, eingereiht zwischen den Mietern. 0 € gilt als eingetragen.
        Billing::Result result = Billing::calculate(statement, apartments, tenancies);
        QCOMPARE(result.vacancies.size(), 3);
        QCOMPARE(result.vacancies.at(0).position, 1);
        QCOMPARE(result.vacancies.at(0).heatingCents, std::optional<qint64>(5000));
        QCOMPARE(result.vacancies.at(1).position, 2);
        QVERIFY(!result.vacancies.at(1).heatingCents);
        QCOMPARE(result.vacancies.at(2).position, 2);
        QCOMPARE(result.vacancies.at(2).heatingCents, std::optional<qint64>(0));
        QCOMPARE(result.problems,
                 QStringList(u"Heizkosten fehlen: Leerstand 1 · EG, 01.10.2025 bis 31.12.2025"_s));
        QVERIFY(result.shares.at(1).balanceCents()); // der Brief geht trotzdem
        QCOMPARE(result.distributedCents, 70000); // Leerstand trägt der Vermieter

        // Der Betrag bleibt, wenn sich der Auszug davor verschiebt.
        tenancies[0].end = QDate(2025, 3, 10);
        result = Billing::calculate(statement, apartments, tenancies);
        QCOMPARE(result.vacancies.at(0).vacancy.from, QDate(2025, 3, 11));
        QCOMPARE(result.vacancies.at(0).heatingCents, std::optional<qint64>(5000));

        // Auch der Leerstand zählt mit, wenn zu viel verteilt ist.
        statement.vacancies.insert({apartment, tenancies.at(1).id}, 25001);
        result = Billing::calculate(statement, apartments, tenancies);
        QCOMPARE(result.problems.size(), 1);
        QVERIFY(result.problems.at(0).contains(u"zusammen höher"_s));

        // Ohne Messdienst ist beim Leerstand nichts einzutragen.
        statement.costs = {{u"Garten"_s, CostKey::Unit, 10000}};
        QCOMPARE(Billing::calculate(statement, apartments, tenancies).problems, QStringList());

        QVERIFY(TenancyRepository(*m_db).remove(tenancies.at(0).id));
        QCOMPARE(rows(u"vacancy_value"_s), 1);
        QVERIFY(repository.remove(statement.id));
        QCOMPARE(rows(u"vacancy_value"_s), 0);
    }

    // Fehlt nur ein früherer Mieter, zahlen die anderen zu viel. Das muss jemand klären.
    void timeBeforeFirstTenantNeedsConfirmation()
    {
        QList<Apartment> apartments{{u"a"_s, {}, u"EG"_s, 5000, 1}, {u"b"_s, {}, u"OG"_s, 5000, 2}};
        QList<Tenancy> tenancies{{u"t"_s, u"a"_s, u"T"_s, {2020, 1, 1}, {}, 2},
                                 {u"neu"_s, u"b"_s, u"N"_s, {2025, 7, 1}, {}, 1}};
        Statement statement;
        statement.year = 2025;
        statement.costs = {{u"Müll"_s, CostKey::Persons, 10000}, {u"Garten"_s, CostKey::Unit, 10000},
                           {u"Heizung"_s, CostKey::Heating, 10000}};
        for (const QString &id : {u"t"_s, u"neu"_s})
            statement.tenants.insert(id, {5000, {}, 0, 0});
        const QString missing = u"Kein Mieter eingetragen: 2 · OG (01.01.2025 bis 30.06.2025)"_s;

        Billing::Result result = Billing::calculate(statement, apartments, tenancies);
        QCOMPARE(result.vacancies.size(), 1);
        QVERIFY(result.vacancies.at(0).beforeFirst);
        QVERIFY(!result.vacancies.at(0).confirmed);
        QCOMPARE(result.problems, QStringList(missing));
        const Billing::Share &share = result.shares.at(0);
        QCOMPARE(share.lines.at(0).missing, missing); // hängt an den Personentagen
        QCOMPARE(share.lines.at(1).amountCents, 5000); // hängt nicht am früheren Mieter
        QVERIFY(!share.balanceCents());
        QCOMPARE(Billing::vacantText(apartments.at(1), tenancies, {2025, 6, 30}),
                 u"KEIN MIETER EINGETRAGEN"_s);

        // Andere Lücken stehen trotzdem gleich mit da.
        tenancies[0].persons.reset();
        QCOMPARE(Billing::calculate(statement, apartments, tenancies).problems,
                 (QStringList{missing, u"Personenzahl fehlt: T"_s}));
        tenancies[0].persons = 2;

        // Bestätigt leer ab 2025: Das gilt nicht auch schon für die Jahre davor.
        apartments[1].vacantSince = QDate(2025, 1, 1);
        result = Billing::calculate(statement, apartments, tenancies);
        QCOMPARE(result.problems,
                 QStringList(u"Heizkosten fehlen: Leerstand 2 · OG, 01.01.2025 bis 30.06.2025"_s));
        QCOMPARE(result.shares.at(0).lines.at(0).amountCents, 7987); // 730 von 914 Personentagen
        QVERIFY(result.shares.at(0).balanceCents());
        QCOMPARE(Billing::vacantText(apartments.at(1), tenancies, {2025, 6, 30}), u"LEERSTAND"_s);
        statement.year = 2024;
        QVERIFY(!Billing::calculate(statement, apartments, tenancies).vacancies.at(0).confirmed);
        statement.year = 2025;

        // Oder der frühere Mieter wird nachgetragen: Danach ist es ein gewöhnlicher Leerstand.
        apartments[1].vacantSince = {};
        tenancies.append({u"alt"_s, u"b"_s, u"A"_s, {2020, 1, 1}, QDate(2024, 12, 31)});
        result = Billing::calculate(statement, apartments, tenancies);
        QVERIFY(!result.vacancies.at(0).beforeFirst);
        QVERIFY(result.vacancies.at(0).confirmed);
        QVERIFY(result.shares.at(0).lines.at(0).missing.isEmpty());
    }

    void confirmedVacancyIsStoredWithStatement()
    {
        const QString id = addApartment(u"Haus"_s, u"EG"_s);
        const QString house = HouseRepository(*m_db).all()->at(0).id;
        ApartmentRepository apartments(*m_db);
        StatementRepository repository(*m_db);
        const auto since = [&] { return apartments.find(id, {2025, 1, 1})->vacantSince; };
        Statement statement;
        statement.houseId = house;
        QVERIFY(!repository.save(statement, {{id, {2025, 1, 1}}})); // ohne Jahr
        QVERIFY(!since().isValid());
        statement.year = 2025;
        QVERIFY(repository.save(statement, {{id, {2025, 1, 1}}}));
        QCOMPARE(since(), QDate(2025, 1, 1));

        // Weder die Abrechnung noch die Wohnung verlieren es beim nächsten Speichern.
        QVERIFY(repository.save(statement));
        Apartment apartment = *apartments.find(id, {2025, 1, 1});
        QVERIFY(apartments.save(apartment));
        QCOMPARE(since(), QDate(2025, 1, 1));
        QVERIFY(repository.save(statement, {{id, QDate()}}));
        QVERIFY(!since().isValid());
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
        QList<Apartment> apartments{{u"a"_s, {}, u"A"_s, 5000}, {u"b"_s, {}, u"B"_s, 5000},
                                          {u"c"_s, {}, u"Leer"_s, 5000}};
        apartments[2].vacantSince = QDate(2020, 1, 1);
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
        QCOMPARE(list.at(0).agreed->operatingCents, 96000);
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

    // Wohnung mit zwei Zählern und einem Mieterwechsel im Jahr 2025.
    void waterFollowsLastReading()
    {
        const QString apartment = addApartment(u"Haus"_s, u"EG"_s);
        QVERIFY(addTenancy(apartment, u"A"_s, {2020, 1, 1}, QDate(2025, 10, 31)));
        QVERIFY(addTenancy(apartment, u"B"_s, {2025, 11, 1}));
        const auto tenancies = *TenancyRepository(*m_db).ofApartment(apartment);
        const QString b = tenancies.at(0).id;
        const QString a = tenancies.at(1).id;
        const QString house = HouseRepository(*m_db).all()->at(0).id;
        WaterRepository repository(*m_db);

        WaterSheet first{{}, house, 2024,
                         {{u"bad"_s, apartment, u"Bad"_s, u"1001"_s, {{a, {50000, 75000}}}},
                          {u"keller"_s, apartment, u"Keller"_s, {}, {{a, {20500, 28000}}}}}};
        QVERIFY2(repository.save(first), qPrintable(repository.errorString()));
        QCOMPARE(repository.consumption(house, 2024)->value(a), 32500);
        QVERIFY(repository.consumption(house, 2023)->isEmpty());

        // Der alte Stand kommt vom Vorjahr und dann vom Vormieter, nichts zählt doppelt.
        WaterSheet second{{}, house, 2025,
                          {{u"bad"_s, apartment, u"Bad"_s, u"1001"_s,
                            {{a, {{}, 96000}}, {b, {{}, 98000}}}},
                           {u"keller"_s, apartment, u"Keller"_s, {},
                            {{a, {{}, 31000}}, {b, {{}, 31000}}}}}};
        QVERIFY2(repository.save(second), qPrintable(repository.errorString()));
        const WaterSheet stored = *repository.find(second.id);
        QCOMPARE(stored.meters.size(), 2);
        QCOMPARE(stored.meters.at(0).number, u"1001"_s);
        QVERIFY(!stored.meters.at(0).readings.value(a).startMilli);
        QCOMPARE(stored.meters.at(0).readings.value(b).endMilli, std::optional<qint64>(98000));
        QHash<QString, qint64> used = *repository.consumption(house, 2025);
        QCOMPARE(used.value(a), 24000);
        QCOMPARE(used.value(b), 2000);
        QCOMPARE(repository.evaluate(stored)->totalMilli, 26000);
        QVERIFY(repository.evaluate(stored)->problems.isEmpty());

        // Eine Korrektur im Vorjahr wirkt auch hier.
        first.meters[0].readings[a].endMilli = 76000;
        QVERIFY(repository.save(first));
        QCOMPARE(repository.consumption(house, 2025)->value(a), 23000);

        // Fehlt ein Stand oder ist er zu niedrig, gibt es keinen Verbrauch.
        second.meters[0].readings[b].endMilli = 95000;
        second.meters[1].readings[a].endMilli.reset();
        QVERIFY(repository.save(second));
        QVERIFY(repository.consumption(house, 2025)->isEmpty());
        const QStringList problems = repository.evaluate(second)->problems;
        QCOMPARE(problems, QStringList({u"Stand fehlt: A, B"_s,
                                        u"Neuer Stand niedriger als der alte: B (Bad)"_s}));

        // Getauschter Zähler: der alte endet, der neue beginnt mit eigenem Stand.
        second.meters[0].readings = {{a, {{}, 84000}}, {b, {{}, 85000}}};
        second.meters[1].readings = {{a, {{}, 28000}}, {b, {{}, 28000}}};
        second.meters.append({u"neu"_s, apartment, u"Bad neu"_s, {}, {{a, {0, 0}}, {b, {{}, 4000}}}});
        QVERIFY(repository.save(second));
        used = *repository.consumption(house, 2025);
        QCOMPARE(used.value(a), 8000);
        QCOMPARE(used.value(b), 5000);

        WaterSheet twice{{}, house, 2025, {}};
        QVERIFY(!repository.save(twice));
        WaterSheet nameless{{}, house, 2026, {{u"x"_s, apartment, u" "_s, {}}}};
        QVERIFY(!repository.save(nameless));

        // Löschen des Mieters lässt die Zähler stehen, Löschen der Wohnung nicht.
        QVERIFY(TenancyRepository(*m_db).remove(a));
        QCOMPARE(rows(u"water_reading"_s), 3);
        QCOMPARE(rows(u"water_meter"_s), 5);
        QVERIFY(ApartmentRepository(*m_db).remove(apartment));
        QCOMPARE(rows(u"water_meter"_s), 0);
        QCOMPARE(rows(u"water_sheet"_s), 2);
        QVERIFY(HouseRepository(*m_db).remove(house));
        QCOMPARE(rows(u"water_sheet"_s), 0);
    }

    // Die Hauptwasseruhr dient nur zum Vergleich und ändert am Verbrauch der Mieter nichts.
    void mainMeterIsComparedWithTenants()
    {
        const QString apartment = addApartment(u"Haus"_s, u"EG"_s);
        QVERIFY(addTenancy(apartment, u"A"_s, {2020, 1, 1}));
        const QString a = TenancyRepository(*m_db).ofApartment(apartment)->at(0).id;
        const QString house = HouseRepository(*m_db).all()->at(0).id;
        WaterRepository repository(*m_db);
        WaterSheet first{{}, house, 2024, {{u"bad"_s, apartment, u"Bad"_s, {}, {{a, {0, 30000}}}}},
                         {{u"haupt"_s, u"Hauptwasseruhr"_s, u"7"_s, {100000, 135000}}}};
        WaterSheet second{{}, house, 2025, {{u"bad"_s, apartment, u"Bad"_s, {}, {{a, {{}, 70000}}}}},
                          {{u"haupt"_s, u"Hauptwasseruhr"_s, u"7"_s, {{}, 180500}}}};
        QVERIFY2(repository.save(first), qPrintable(repository.errorString()));
        QVERIFY2(repository.save(second), qPrintable(repository.errorString()));

        // Der alte Stand kommt aus dem Vorjahr.
        const WaterSheet stored = *repository.find(second.id);
        QCOMPARE(stored.mainMeters.size(), 1);
        QCOMPARE(stored.mainMeters.at(0).number, u"7"_s);
        QVERIFY(!stored.mainMeters.at(0).reading.startMilli);
        Water::Result result = *repository.evaluate(stored);
        QCOMPARE(result.mainLines.at(0).startMilli, std::optional<qint64>(135000));
        QCOMPARE(result.mainMilli, std::optional<qint64>(45500));
        QCOMPARE(result.totalMilli, 40000);
        QVERIFY(result.problems.isEmpty());

        // Nach einem Tausch zählen beide zusammen.
        second.mainMeters[0].reading.endMilli = 150000;
        second.mainMeters.append({u"neu"_s, u"Hauptwasseruhr neu"_s, {}, {0, 26000}});
        QCOMPARE(repository.evaluate(second)->mainMilli, std::optional<qint64>(41000));

        // Fehlt ein Stand oder ist er zu niedrig, bleiben die Wasserstände trotzdem vollständig.
        second.mainMeters[1].reading.endMilli.reset();
        QVERIFY(!repository.evaluate(second)->mainMilli);
        second.mainMeters.removeLast();
        second.mainMeters[0].reading.endMilli = 1000;
        result = *repository.evaluate(second);
        QVERIFY(!result.mainMilli);
        QVERIFY(result.problems.isEmpty());
        QCOMPARE(repository.consumption(house, 2025)->value(a), 40000);

        second.mainMeters[0].name = u" "_s;
        QVERIFY(!repository.save(second));
        second.mainMeters.clear();
        QVERIFY(repository.save(second));
        QVERIFY(!repository.evaluate(second)->mainMilli);
        QCOMPARE(rows(u"main_meter"_s), 1);
        QVERIFY(repository.remove(first.id));
        QCOMPARE(rows(u"main_meter"_s), 0);
    }

    void vacantYearHasNoLastReading()
    {
        const QString apartment = addApartment(u"Haus"_s, u"EG"_s);
        QVERIFY(addTenancy(apartment, u"A"_s, {2020, 1, 1}, QDate(2023, 12, 31)));
        QVERIFY(addTenancy(apartment, u"B"_s, {2025, 3, 1}));
        const QString house = HouseRepository(*m_db).all()->at(0).id;
        WaterRepository repository(*m_db);
        const WaterMeter meter{u"bad"_s, apartment, u"Bad"_s, {}};
        WaterSheet vacant{{}, house, 2024, {meter}};
        QVERIFY(repository.save(vacant));
        QVERIFY(repository.evaluate(vacant)->shares.isEmpty());
        const WaterSheet next{{}, house, 2025, {meter}};
        const auto result = repository.evaluate(next);
        QCOMPARE(result->shares.size(), 1);
        QVERIFY(!result->shares.at(0).lines.at(0).previousMilli);
        // Ohne Zähler wird das benannt.
        QCOMPARE(repository.evaluate({{}, house, 2025, {}})->problems,
                 QStringList{u"Kein Zähler eingetragen: B"_s});
    }

    void waterFillsStatementAndDeviates()
    {
        const QString apartment = addApartment(u"Haus"_s, u"EG"_s);
        QVERIFY(addTenancy(apartment, u"A"_s, {2020, 1, 1}));
        const Tenancy tenancy = TenancyRepository(*m_db).ofApartment(apartment)->at(0);
        const QString house = HouseRepository(*m_db).all()->at(0).id;
        WaterRepository water(*m_db);
        StatementRepository statements(*m_db);
        DeviationRepository repository(*m_db);
        WaterSheet first{{}, house, 2024,
                         {{u"bad"_s, apartment, u"Bad"_s, {}, {{tenancy.id, {0, 35000}}}}}};
        WaterSheet second{{}, house, 2025,
                          {{u"bad"_s, apartment, u"Bad"_s, {}, {{tenancy.id, {{}, 82000}}}}}};
        QVERIFY(water.save(first) && water.save(second));

        Statement statement;
        statement.houseId = house;
        statement.year = 2025;
        statement.costs = {{u"Wasser"_s, CostKey::Water, 10000, true}};
        const auto apartments = *ApartmentRepository(*m_db).ofHouse(house, QDate(2025, 1, 1));
        Billing::Result result = Billing::calculate(statement, apartments, {tenancy},
                                                    *water.consumption(house, 2025));
        QCOMPARE(result.shares.at(0).lines.at(0).share, 47000);
        QVERIFY(result.shares.at(0).lines.at(0).missing.isEmpty());

        // Von Hand Eingetragenes geht vor und ist eine Abweichung.
        statement.tenants.insert(tenancy.id, {{}, 40000, {}, {}});
        QVERIFY(statements.save(statement));
        result = Billing::calculate(statement, apartments, {tenancy},
                                    *water.consumption(house, 2025));
        QCOMPARE(result.shares.at(0).lines.at(0).share, 40000);
        QCOMPARE(repository.all()->size(), 1);
        QCOMPARE(repository.all()->at(0).meteredMilli, std::optional<qint64>(47000));
        QVERIFY(repository.setCleared(repository.all()->at(0), true));
        QVERIFY(repository.all()->at(0).cleared);
        // Monatsbeträge haben damit nichts zu tun, ein anderer Stand schon.
        Tenancy paying = tenancy;
        paying.payments = {{{}, 61000, {}, 14000, 6000}};
        QVERIFY(TenancyRepository(*m_db).save(paying));
        QVERIFY(repository.all()->at(0).cleared);
        second.meters[0].readings[tenancy.id].endMilli = 83000;
        QVERIFY(water.save(second));
        QVERIFY(!repository.all()->at(0).cleared);
        // Wird nach Personen verteilt, ist der Verbrauch ohne Bedeutung.
        statement.costs[0].key = CostKey::Persons;
        QVERIFY(statements.save(statement));
        QCOMPARE(repository.all()->size(), 0);

        // Ein anderer Anfangsstand als zuletzt abgelesen ist ebenfalls eine Abweichung.
        second.meters[0].readings[tenancy.id].startMilli = 34000;
        QVERIFY(water.save(second));
        QList<Deviation> list = *repository.all();
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.at(0).sheetId, second.id);
        QCOMPARE(list.at(0).previousMilli, 35000);
        QVERIFY(repository.setCleared(list.at(0), true));
        QVERIFY(water.save(second));
        QVERIFY(repository.all()->at(0).cleared);
        QVERIFY(repository.setCleared(list.at(0), false));
        QVERIFY(!repository.all()->at(0).cleared);
        QVERIFY(repository.setCleared(list.at(0), true));
        first.meters[0].readings[tenancy.id].endMilli = 36000;
        QVERIFY(water.save(first));
        QVERIFY(!repository.all()->at(0).cleared);
        first.meters[0].readings[tenancy.id].endMilli = 34000;
        QVERIFY(water.save(first));
        QCOMPARE(repository.all()->size(), 0);
    }

    void incomeAddsUpActualMonths()
    {
        const QList<Apartment> apartments{{u"1"_s, {}, u"EG"_s, 9000}, {u"2"_s, {}, u"OG"_s, 6500},
                                          {u"3"_s, {}, u"DG"_s, {}}};
        // Mieterhöhung im September, Auszug Ende März, Einzug im Mai.
        Tenancy a{u"a"_s, u"1"_s, u"A"_s, {2020, 1, 1}, {}};
        a.payments = {{{}, 61000, 3500, 18500, 8000}, {{2026, 9, 1}, 64000, 3500, 18500, 8000}};
        Tenancy b{u"b"_s, u"2"_s, u"B"_s, {2020, 1, 1}, QDate(2026, 3, 31)};
        b.payments = {{{}, 43000, {}, 14500, {}}};
        Tenancy c{u"c"_s, u"2"_s, u"C"_s, {2026, 5, 15}, {}};
        c.payments = {{{}, 46500, {}, 14500, {}}};

        Income::Result result = Income::evaluate({2026, 4, 20}, apartments, {c, b, a});
        QCOMPARE(result.month, QDate(2026, 4, 1));
        QCOMPARE(result.lines.size(), 3);
        QCOMPARE(result.lines.at(0).payment.totalCents(), 83000);
        QCOMPARE(result.lines.at(0).centsPerSquareMeter(), std::optional<qint64>(678));
        QCOMPARE(result.lines.at(0).nextText(), u"ab 09.2026: Kaltmiete 640,00 €"_s);
        QVERIFY(!result.lines.at(1).tenancy); // leer im April
        QVERIFY(!result.lines.at(2).centsPerSquareMeter());
        QCOMPARE(result.areaCenti, 15500);
        QCOMPARE(result.monthSum.totalCents(), 83000);
        // Das Jahr zählt jeden Monat mit seinem eigenen Betrag, der Mai ist angefangen und voll.
        QCOMPARE(result.yearSum.rentCents, 8 * 61000 + 4 * 64000 + 3 * 43000 + 8 * 46500);
        QCOMPARE(result.yearSum.garageCents, 12 * 3500);
        QCOMPARE(result.yearSum.ancillaryCents, 12 * 18500 + 11 * 14500);
        QVERIFY(result.problems.isEmpty());

        result = Income::evaluate({2026, 11, 1}, apartments, {a, b, c});
        QCOMPARE(result.monthSum.rentCents, 110500);
        QCOMPARE(result.monthSum.totalCents(), 110500 + 3500 + 33000);
        QVERIFY(result.lines.at(0).nextText().isEmpty());

        // Fehlendes wird benannt, auch wenn es nur andere Monate betrifft.
        b.payments.clear();
        c.payments[0].ancillaryCents.reset();
        result = Income::evaluate({2026, 11, 1}, apartments, {a, b, c});
        QCOMPARE(result.problems, QStringList({u"Nebenkosten fehlen: C"_s,
                                               u"In anderen Monaten von 2026 fehlen Beträge: B"_s}));
        result = Income::evaluate({2026, 2, 1}, apartments, {a, b, c});
        QCOMPARE(result.problems, QStringList({u"Monatsbeträge fehlen: B"_s,
                                               u"In anderen Monaten von 2026 fehlen Beträge: C"_s}));
        QCOMPARE(Income::evaluate({2019, 2, 1}, apartments, {a, b, c}).yearSum.totalCents(), 0);
    }

    void yearlyIncomeCountsTodaysTenants()
    {
        Tenancy a{u"a"_s, u"1"_s, u"A"_s, {2020, 1, 1}, {}};
        a.payments = {{{}, 61000, 3500, 18500, 8000}, {{2026, 9, 1}, 64000, 3500, 18500, 8000}};
        Tenancy b{u"b"_s, u"2"_s, u"B"_s, {2020, 1, 1}, QDate(2026, 5, 14)};
        b.payments = {{{}, 43000, {}, 14500, {}}};
        Tenancy c{u"c"_s, u"2"_s, u"C"_s, {2026, 5, 15}, {}};
        c.payments = {{{}, 46500, {}, {}, {}}};
        const auto yearly = [&](const QDate &day) { return Income::yearly(day, {c, b, a}); };

        // Mitten im Monat gewechselt: Es zählt nur, wer an dem Tag dort wohnt.
        QCOMPARE(yearly({2026, 5, 14}).cents, 12 * (61000 + 3500 + 43000));
        QCOMPARE(yearly({2026, 5, 15}).cents, 12 * (61000 + 3500 + 46500));
        QCOMPARE(yearly({2026, 9, 1}).cents, 12 * (64000 + 3500 + 46500)); // Mieterhöhung
        QCOMPARE(yearly({2019, 1, 1}).cents, 0);
        // Fehlende Nebenkosten stören nicht, eine fehlende Miete nur, solange der Mieter da ist.
        QVERIFY(yearly({2026, 5, 15}).complete);
        b.payments.clear();
        QVERIFY(!yearly({2026, 5, 14}).complete);
        QVERIFY(yearly({2026, 5, 15}).complete);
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
            QStringList statements{u"DROP INDEX house_number"_s,
                                   u"ALTER TABLE house DROP COLUMN number"_s,
                                   u"ALTER TABLE house DROP COLUMN position"_s,
                                   u"DROP INDEX apartment_number"_s,
                                   u"ALTER TABLE apartment DROP COLUMN number"_s,
                                   u"ALTER TABLE apartment DROP COLUMN position"_s,
                                   u"DROP TABLE cleared_reading"_s, u"DROP TABLE water_reading"_s,
                                   u"DROP TABLE main_meter"_s,
                                   u"DROP TABLE water_meter"_s, u"DROP TABLE water_sheet"_s,
                                   u"DROP TABLE cleared_deviation"_s, u"DROP TABLE payment"_s,
                                   u"DROP TABLE person_change"_s,
                                   u"ALTER TABLE tenancy DROP COLUMN persons"_s,
                                   u"ALTER TABLE tenant_values ADD COLUMN persons INTEGER"_s,
                                   u"ALTER TABLE tenant_values DROP COLUMN operating_prepaid_cents"_s,
                                   u"ALTER TABLE tenant_values DROP COLUMN heating_prepaid_cents"_s,
                                   u"DROP TABLE landlord"_s,
                                   u"ALTER TABLE cost DROP COLUMN is_water"_s,
                                   u"ALTER TABLE statement ADD COLUMN water_milli INTEGER"_s,
                                   u"ALTER TABLE tenancy DROP COLUMN salutation"_s,
                                   u"DROP TABLE vacancy_value"_s,
                  u"ALTER TABLE apartment DROP COLUMN vacant_since"_s,
                  u"ALTER TABLE tenancy DROP COLUMN title"_s,
                                   u"ALTER TABLE tenancy DROP COLUMN street"_s,
                                   u"ALTER TABLE tenancy DROP COLUMN town"_s,
                                   u"PRAGMA user_version = 3"_s};
            const QList<std::pair<int, int>> years{{2023, 2}, {2024, 2}, {2025, 3}};
            for (const auto &[year, persons] : years) {
                statements << u"INSERT INTO statement (id, house_id, year) VALUES ('%1', '%2', %1)"_s
                                  .arg(year).arg(house)
                           << u"INSERT INTO tenant_values (statement_id, tenancy_id, persons,"
                              u" heating_cents) VALUES ('%1', '%2', %3, 100)"_s
                                  .arg(year).arg(id).arg(persons);
            }
            for (const auto &[position, name] : {std::pair(0, u"Abwasser"_s), std::pair(1, u"Wasser"_s),
                                                 std::pair(2, u"Wasseruhr"_s)})
                statements << u"INSERT INTO cost (statement_id, position, name, cost_key)"
                              u" VALUES ('2025', %1, '%2', 'persons')"_s.arg(position).arg(name);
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
