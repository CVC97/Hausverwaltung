#include "ApartmentRepository.h"
#include "Database.h"
#include "Format.h"
#include "HouseRepository.h"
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

    void parseArea()
    {
        QCOMPARE(Format::parseArea(u"72,5"_s), std::optional(7250));
        QCOMPARE(Format::parseArea(u"72.05 m²"_s), std::optional(7205));
        QCOMPARE(Format::parseArea(u"80"_s), std::optional(8000));
        for (const QString &bad : {u""_s, u"0"_s, u"-5"_s, u"72,555"_s, u"1.200"_s, u"groß"_s})
            QVERIFY2(!Format::parseArea(bad), qPrintable(bad));
        QCOMPARE(Format::area(7205), u"72,05"_s);
    }

private:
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
