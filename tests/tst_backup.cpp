#include "ApartmentRepository.h"
#include "BackupModel.h"
#include "BackupStore.h"
#include "Database.h"
#include "HouseRepository.h"

#include <QDir>
#include <QSettings>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestBackup : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
        start();
        QVERIFY2(m_store->open(), qPrintable(m_store->errorString()));
    }

    void backupOnlyWhenSomethingChanged()
    {
        restart();
        QCOMPARE(m_store->entries().size(), 0); // leeres Programm
        addHouse(u"A"_s);
        restart();
        QCOMPARE(m_store->entries().size(), 1);
        restart();
        QVERIFY(m_store->createIfChanged());
        QCOMPARE(m_store->entries().size(), 1);
        addHouse(u"B"_s);
        QVERIFY(m_store->createIfChanged());
        QCOMPARE(m_store->entries().size(), 2);
        QCOMPARE(m_store->describe(m_store->entries().at(0).path),
                 std::optional(u"2 Häuser, 0 Wohnungen und 0 Mieter"_s));
        QCOMPARE(m_store->describe(m_store->entries().at(1).path),
                 std::optional(u"1 Haus, 0 Wohnungen und 0 Mieter"_s));
    }

    void restoreBringsBackAndKeepsPresent()
    {
        addHouse(u"Alt"_s);
        QVERIFY(m_store->create());
        const QString old = m_store->entries().at(0).path;
        addHouse(u"Neu"_s);
        QVERIFY2(m_store->restore(old), qPrintable(m_store->errorString()));
        QCOMPARE(names(), QStringList{u"Alt"_s});
        // Der Stand davor ist gesichert und lässt sich ebenfalls zurückholen.
        QCOMPARE(m_store->entries().size(), 2);
        QVERIFY(m_store->restore(m_store->entries().at(0).path));
        QCOMPARE(names(), (QStringList{u"Alt"_s, u"Neu"_s}));
        addHouse(u"Weiter"_s); // die Verbindung ist danach voll benutzbar
        restart();
        QCOMPARE(names().size(), 3);
        QCOMPARE(leftovers(), QStringList());
    }

    void exportWorksOnAnotherComputer()
    {
        addHouse(u"Umzug"_s);
        const QString file = m_dir->filePath(u"Export ä.sqlite"_s);
        QVERIFY2(m_store->exportTo(file), qPrintable(m_store->errorString()));
        QVERIFY(m_store->exportTo(file)); // Überschreiben ist erlaubt
        QVERIFY(!m_store->exportTo(m_dir->filePath(u"daten.sqlite"_s)));

        QTemporaryDir other;
        Database database;
        BackupStore store(database, other.filePath(u"daten.sqlite"_s), other.filePath(u"S"_s));
        QVERIFY(store.open());
        QVERIFY2(store.restore(file), qPrintable(store.errorString()));
        QCOMPARE(HouseRepository(database).all()->at(0).name, u"Umzug"_s);
    }

    void unusableFilesChangeNothing()
    {
        addHouse(u"Bleibt"_s);
        const QString text = m_dir->filePath(u"text.sqlite"_s);
        write(text, "kein SQLite, sondern nur ein langer Text ohne jede Bedeutung");
        const QString newer = m_dir->filePath(u"neuer.sqlite"_s);
        QVERIFY(m_store->exportTo(newer));
        setVersion(newer, 9999);
        for (const QString &file : {text, newer, m_dir->filePath(u"fehlt.sqlite"_s)}) {
            QVERIFY2(!m_store->restore(file), qPrintable(file));
            QVERIFY(!m_store->errorString().isEmpty());
        }
        QVERIFY(!m_store->restore(newer));
        QVERIFY(m_store->errorString().contains(u"neueren Programmversion"_s));
        QCOMPARE(names(), QStringList{u"Bleibt"_s});
        QVERIFY(!QFile::exists(m_dir->filePath(u"fehlt.sqlite"_s)));
    }

    void damagedDataCanBeReplaced()
    {
        addHouse(u"Gut"_s);
        QVERIFY(m_store->create());
        m_store.reset();
        m_database.reset();
        const QByteArray damaged("kaputt, aber lang genug, um nicht als leer zu gelten");
        write(m_dir->filePath(u"daten.sqlite"_s), damaged);
        start();
        QVERIFY(!m_store->open());
        QVERIFY(!m_store->errorString().isEmpty());
        QVERIFY2(m_store->restore(m_store->entries().at(0).path), qPrintable(m_store->errorString()));
        QCOMPARE(names(), QStringList{u"Gut"_s});
        // Die beschädigte Datei bleibt für eine Rettung erhalten.
        const QStringList kept = QDir(m_dir->path()).entryList({u"*.defekt*"_s});
        QCOMPARE(kept.size(), 1);
        QFile file(m_dir->filePath(kept.at(0)));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), damaged);
    }

    void interruptedRestoreIsRepaired()
    {
        addHouse(u"A"_s);
        m_store.reset();
        m_database.reset();
        const QString file = m_dir->filePath(u"daten.sqlite"_s);
        QVERIFY(QFile::rename(file, file + u".alt"_s));
        start();
        QVERIFY(m_store->open());
        QCOMPARE(names(), QStringList{u"A"_s});
    }

    void migrationIsPrecededByBackup()
    {
        m_store.reset();
        m_database.reset();
        const QString file = m_dir->filePath(u"daten.sqlite"_s);
        QVERIFY(QFile::remove(file));
        const QString name = u"v1"_s;
        {
            QSqlDatabase old = QSqlDatabase::addDatabase(u"QSQLITE"_s, name);
            old.setDatabaseName(file);
            QVERIFY(old.open());
            QSqlQuery query(old);
            QVERIFY(query.exec(u"CREATE TABLE house (id TEXT PRIMARY KEY NOT NULL, name TEXT NOT "
                               u"NULL, street TEXT NOT NULL DEFAULT '', postal_code TEXT NOT NULL "
                               u"DEFAULT '', city TEXT NOT NULL DEFAULT '')"_s));
            QVERIFY(query.exec(u"INSERT INTO house (id, name) VALUES ('1', 'Bestand')"_s));
            QVERIFY(query.exec(u"PRAGMA user_version = 1"_s));
        }
        QSqlDatabase::removeDatabase(name);
        start();
        QVERIFY2(m_store->open(), qPrintable(m_store->errorString()));
        QCOMPARE(m_store->entries().size(), 1);
        const QString backup = m_store->entries().at(0).path;
        QCOMPARE(version(backup), 1); // Stand vor der Umstellung
        QCOMPARE(m_store->describe(backup),
                 std::optional(u"1 Haus, 0 Wohnungen und 0 Mieter"_s));
        QVERIFY2(m_store->restore(backup), qPrintable(m_store->errorString()));
        QCOMPARE(names(), QStringList{u"Bestand"_s});
        Apartment apartment{{}, u"1"_s, u"EG"_s, {}};
        QVERIFY(ApartmentRepository(*m_database).save(apartment)); // wieder umgestellt
    }

    void secondPlaceMayBeMissing()
    {
        addHouse(u"A"_s);
        QVERIFY(m_store->create());
        const QString stick = m_dir->filePath(u"stick"_s);
        QVERIFY(!m_store->copyNewestTo(stick));
        QVERIFY(!QDir(stick).exists()); // nichts an falscher Stelle anlegen
        QVERIFY(QDir().mkpath(stick));
        QVERIFY2(m_store->copyNewestTo(stick), qPrintable(m_store->errorString()));
        QVERIFY(m_store->copyNewestTo(stick));
        QCOMPARE(BackupStore::entriesAt(stick).size(), 1);
        QVERIFY(m_store->describe(BackupStore::entriesAt(stick).at(0).path));
    }

    void oldBackupsAreThinnedOut()
    {
        addHouse(u"A"_s);
        QDir().mkpath(m_store->folder());
        const QDir folder(m_store->folder());
        const auto add = [&folder](const QDateTime &time) {
            write(folder.filePath(u"Hausverwaltung-Sicherung %1.sqlite"_s
                                      .arg(time.toString(u"yyyy-MM-dd HH-mm-ss"_s))), "x");
        };
        // Zwei Winter mit je 25 Tagen Arbeit, dazwischen Pause.
        for (int day = 1; day <= 25; ++day) {
            add(QDate(2020, 1, day).startOfDay().addSecs(36000));
            add(QDate(2021, 1, day).startOfDay().addSecs(36000));
        }
        write(folder.filePath(u"Eigene Datei 2020-01-01.sqlite"_s), "x");
        QVERIFY2(m_store->create(), qPrintable(m_store->errorString()));

        // Der letzte Winter bleibt trotz der langen Pause vollständig, dazu vier Tage des
        // vorletzten, damit es 30 sind.
        QCOMPARE(m_store->entries().size(), 30);
        QCOMPARE(m_store->entries().at(25).time.date(), QDate(2021, 1, 1));
        QCOMPARE(m_store->entries().constLast().time.date(), QDate(2020, 1, 22));
        for (int day = 1; day <= 28; ++day)
            add(QDate(2022, 2, day).startOfDay().addSecs(36000));
        QVERIFY(m_store->create());
        QCOMPARE(m_store->entries().constLast().time.date(), QDate(2020, 1, 25));
        QVERIFY(folder.exists(u"Eigene Datei 2020-01-01.sqlite"_s));
    }

    void closingNoticesMissingCopy()
    {
        QSettings settings(m_dir->filePath(u"einstellungen.ini"_s), QSettings::IniFormat);
        BackupModel model(*m_store, settings);
        QCOMPARE(model.closingProblem(), QString()); // nichts eingetragen
        QCOMPARE(model.reminder(), QString());
        addHouse(u"A"_s);
        QCOMPARE(model.closingProblem(), QString()); // kein zweiter Ort gewählt
        QCOMPARE(m_store->entries().size(), 1);
        QVERIFY(model.reminder().contains(u"nur auf diesem Computer"_s));
        model.remindLater();
        QCOMPARE(model.reminder(), QString());

        const QString stick = m_dir->filePath(u"stick"_s);
        QVERIFY(QDir().mkpath(stick));
        model.chooseSecondPlace(QUrl::fromLocalFile(stick));
        QCOMPARE(model.errorMessage(), QString());
        QCOMPARE(model.closingProblem(), QString());

        // Stick abgezogen: ohne Änderung kein Hinweis, mit Änderung sofort.
        QVERIFY(QDir().rename(stick, stick + u"-weg"_s));
        QCOMPARE(model.closingProblem(), QString());
        QCOMPARE(model.reminder(), QString());
        QTest::qWait(1100); // die Namen der Sicherungen sind sekundengenau
        addHouse(u"B"_s);
        QVERIFY(model.closingProblem().contains(u"zweiten Ort"_s));
        QVERIFY(model.reminder().contains(u"nicht mehr aktuell"_s));

        // Wieder eingesteckt.
        QVERIFY(QDir().rename(stick + u"-weg"_s, stick));
        QCOMPARE(model.closingProblem(), QString());
        QCOMPARE(model.reminder(), QString());
        QCOMPARE(BackupStore::entriesAt(stick).size(), 2);
    }

private:
    void start()
    {
        m_database = std::make_unique<Database>();
        m_store = std::make_unique<BackupStore>(*m_database, m_dir->filePath(u"daten.sqlite"_s),
                                                m_dir->filePath(u"Sicherungen"_s));
    }

    void restart()
    {
        m_store.reset();
        m_database.reset();
        start();
        QVERIFY2(m_store->open(), qPrintable(m_store->errorString()));
    }

    void addHouse(const QString &name)
    {
        QTest::qWait(20); // die Änderungszeit der Datei muss sich unterscheiden
        House house{{}, name, {}, {}, {}};
        QVERIFY(HouseRepository(*m_database).save(house));
    }

    QStringList names()
    {
        QStringList result;
        const auto houses = HouseRepository(*m_database).all();
        if (houses) {
            for (const House &house : *houses)
                result << house.name;
        }
        return result;
    }

    QStringList leftovers() const
    {
        return QDir(m_dir->path()).entryList({u"*.neu"_s, u"*.alt"_s, u"*.import"_s, u"*defekt*"_s});
    }

    static void write(const QString &path, const QByteArray &content)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly) && file.write(content) == content.size());
    }

    static int query(const QString &path, const QString &statement)
    {
        int result = -1;
        {
            QSqlDatabase db = QSqlDatabase::addDatabase(u"QSQLITE"_s, u"pruefung"_s);
            db.setDatabaseName(path);
            db.open();
            QSqlQuery query(db);
            if (query.exec(statement) && query.next())
                result = query.value(0).toInt();
        }
        QSqlDatabase::removeDatabase(u"pruefung"_s);
        return result;
    }

    static int version(const QString &path) { return query(path, u"PRAGMA user_version"_s); }
    static void setVersion(const QString &path, int version)
    {
        query(path, u"PRAGMA user_version = %1"_s.arg(version));
    }

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<Database> m_database;
    std::unique_ptr<BackupStore> m_store;
};

QTEST_GUILESS_MAIN(TestBackup)
#include "tst_backup.moc"
