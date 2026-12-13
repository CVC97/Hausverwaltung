#include "Database.h"
#include "HouseRepository.h"

#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

class TestHouses : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
        m_file = m_dir->filePath(QStringLiteral("test.sqlite"));
    }

    void housesSurviveReopening()
    {
        {
            Database database;
            QVERIFY2(database.open(m_file), qPrintable(database.errorString()));
            HouseRepository repository(database);
            House b{{}, QStringLiteral("Müllerstraße"), QStringLiteral("Müllerstraße 5"),
                    QStringLiteral("01067"), QStringLiteral("Dresden")};
            House a{{}, QStringLiteral("  altbau "), {}, {}, {}};
            QVERIFY2(repository.add(b), qPrintable(repository.errorString()));
            QVERIFY2(repository.add(a), qPrintable(repository.errorString()));
            QVERIFY(!a.id.isEmpty());
            QVERIFY(a.id != b.id);
        }
        Database database;
        QVERIFY2(database.open(m_file), qPrintable(database.errorString()));
        const auto houses = HouseRepository(database).all();
        QVERIFY(houses);
        QCOMPARE(houses->size(), 2);
        QCOMPARE(houses->at(0).name, QStringLiteral("altbau"));
        QCOMPARE(houses->at(1).name, QStringLiteral("Müllerstraße"));
        QCOMPARE(houses->at(1).postalCode, QStringLiteral("01067"));
    }

    void emptyNameIsRejected()
    {
        Database database;
        QVERIFY(database.open(m_file));
        HouseRepository repository(database);
        House house{{}, QStringLiteral("   "), {}, {}, {}};
        QVERIFY(!repository.add(house));
        QVERIFY(!repository.errorString().isEmpty());
        QCOMPARE(repository.all()->size(), 0);
    }

    void newerFileIsRejected()
    {
        {
            Database database;
            QVERIFY(database.open(m_file));
            QSqlQuery query(database.connection());
            QVERIFY(query.exec(QStringLiteral("PRAGMA user_version = 9999")));
        }
        Database database;
        QVERIFY(!database.open(m_file));
        QVERIFY(!database.errorString().isEmpty());
    }

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    QString m_file;
};

QTEST_GUILESS_MAIN(TestHouses)
#include "tst_houses.moc"
