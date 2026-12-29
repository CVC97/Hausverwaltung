#include "ApartmentRepository.h"
#include "Database.h"
#include "HouseRepository.h"
#include "NavigationModel.h"

#include <QAbstractItemModelTester>
#include <QTest>

using namespace Qt::StringLiterals;

class TestNavigation : public QObject
{
    Q_OBJECT

private slots:
    void treeFollowsDataAndExpansion()
    {
        Database database;
        QVERIFY2(database.open(u":memory:"_s), qPrintable(database.errorString()));
        HouseRepository houses(database);
        ApartmentRepository apartments(database);
        House a{{}, u"A"_s, {}, {}, {}};
        House b{{}, u"B"_s, {}, {}, {}};
        QVERIFY(houses.save(a) && houses.save(b));

        NavigationModel model(database);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        const auto titles = [&model] {
            QStringList result;
            for (int row = 0; row < model.rowCount(); ++row)
                result << model.data(model.index(row), NavigationModel::TitleRole).toString();
            return result.join(u' ');
        };

        QVERIFY(model.load());
        QCOMPARE(titles(), u"A B"_s);
        QVERIFY(!model.data(model.index(0), NavigationModel::ExpandableRole).toBool());

        Apartment one{{}, a.id, u"a1"_s, {}};
        Apartment two{{}, a.id, u"a2"_s, {}};
        QVERIFY(apartments.save(one) && apartments.save(two));
        model.expand(a.id);
        QCOMPARE(titles(), u"A a1 a2 B"_s);
        QVERIFY(model.data(model.index(0), NavigationModel::ExpandedRole).toBool());

        two.name = u"a0"_s;
        QVERIFY(apartments.save(two));
        QVERIFY(apartments.numbering(a.id).setOrder({two.id, one.id})); // wandert nach oben
        QVERIFY(model.load());
        QCOMPARE(titles(), u"A a0 a1 B"_s);
        const auto number = [&model](int row) {
            return model.data(model.index(row), NavigationModel::NumberRole).toString();
        };
        QCOMPARE(number(0), QString()); // nur Wohnungen
        QCOMPARE(number(1), u"2"_s);
        QCOMPARE(number(2), u"1"_s);

        model.toggle(a.id);
        QCOMPARE(titles(), u"A B"_s);
        model.toggle(a.id);
        QVERIFY(apartments.remove(one.id));
        QVERIFY(model.load());
        QCOMPARE(titles(), u"A a0 B"_s);

        QVERIFY(houses.remove(a.id));
        QVERIFY(model.load());
        QCOMPARE(titles(), u"B"_s);
        QVERIFY(houses.remove(b.id));
        QVERIFY(model.load());
        QCOMPARE(model.rowCount(), 0);
    }
};

QTEST_GUILESS_MAIN(TestNavigation)
#include "tst_navigation.moc"
