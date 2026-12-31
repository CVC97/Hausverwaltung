#include "UpdateModel.h"

#include <QCryptographicHash>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestUpdate : public QObject
{
    Q_OBJECT

private slots:
    void readsChanges()
    {
        const QString text = u"# Titel\r\n\r\n## 1.10.0\r\n\r\n- Eins\r\n- Zwei\r\n\r\nText\r\n"
                             u"## 1.1.0\r\n- Alt\r\n"_s;
        QCOMPARE(UpdateModel::changesIn(text, u"1.10.0"_s), (QStringList{u"Eins"_s, u"Zwei"_s}));
        QCOMPARE(UpdateModel::changesIn(text, u"1.1.0"_s), QStringList(u"Alt"_s));
        QCOMPARE(UpdateModel::changesIn(text, u"1.1"_s), QStringList());
        QCOMPARE(UpdateModel::changesIn(text).size(), 3);
    }

    // Erinnert daran, zu jeder neuen Versionsnummer auch etwas aufzuschreiben.
    void thisVersionHasChanges()
    {
        QFile file(QStringLiteral(CHANGELOG));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const qsizetype count = UpdateModel::changesIn(QString::fromUtf8(file.readAll()),
                                                       QStringLiteral(APP_VERSION)).size();
        QVERIFY2(count > 0, "In CHANGELOG.md steht nichts zu Version " APP_VERSION);
        QVERIFY2(count <= 10, "Bitte kurz halten: höchstens zehn Punkte je Version");
    }

    void comparesVersions_data()
    {
        const QString ours = u"https://github.com/CVC97/Hausverwaltung/releases/download/v/S.exe"_s;
        QTest::addColumn<QString>("tag");
        QTest::addColumn<QString>("url");
        QTest::addColumn<QString>("found");
        QTest::addColumn<QString>("message");
        QTest::newRow("newer") << u"v0.10.0"_s << ours << u"0.10.0"_s << u"ist da"_s;
        QTest::newRow("same") << u"v0.2.0"_s << ours << QString() << u"neueste Version"_s;
        QTest::newRow("older") << u"v0.1.9"_s << ours << QString() << u"neueste Version"_s;
        QTest::newRow("no version") << u"test"_s << ours << QString() << u"unverständlich"_s;
        QTest::newRow("trial") << u"v0.3.0-test"_s << ours << QString() << u"unverständlich"_s;
        QTest::newRow("no installer") << u"v0.3.0"_s << ours.chopped(4) << QString()
                                      << u"noch nicht herunterladen"_s;
        QTest::newRow("foreign") << u"v0.3.0"_s << u"https://example.com/S.exe"_s << QString()
                                 << u"noch nicht herunterladen"_s;
    }

    void comparesVersions()
    {
        QFETCH(const QString, tag);
        QFETCH(const QString, url);
        QFETCH(const QString, message);
        const QString json = uR"({"tag_name":"%1","body":"- Neues\r\nText",)"
                             uR"("assets":[{"browser_download_url":"%2"}]})"_s;
        UpdateModel updates(u"0.2.0"_s, {answer(json.arg(tag, url)), github}, {});
        updates.setChangelog(u"## 0.2.0\r\n- Bisheriges\r\n## 0.1.0\r\n- Erstes"_s);
        search(updates);
        QTEST(updates.newVersion(), "found");
        QCOMPARE(updates.changes(), QStringList(updates.newVersion().isEmpty() ? u"Bisheriges"_s
                                                                               : u"Neues"_s));
        // Die Versionen, die darüber noch nicht stehen.
        const QVariantList history = updates.history();
        QCOMPARE(history.size(), updates.newVersion().isEmpty() ? 1 : 2);
        QCOMPARE(history.constLast().toMap().value(u"version"_s), u"0.1.0"_s);
        QCOMPARE(history.constLast().toMap().value(u"changes"_s), QStringList(u"Erstes"_s));
        QCOMPARE(updates.download().isEmpty(), updates.newVersion().isEmpty());
        QVERIFY2(updates.message().contains(message), qPrintable(updates.message()));
        QVERIFY(!updates.canInstall()); // ohne Prüfsumme nur über den Browser
    }

    void saysWhenItFails()
    {
        UpdateModel garbage(u"0.2.0"_s, {answer(u"<html>"_s), github}, {});
        search(garbage);
        QVERIFY(garbage.message().contains(u"unverständlich"_s));

        UpdateModel offline(u"0.2.0"_s, {QUrl(u"http://127.0.0.1:1/"_s), github}, {});
        search(offline);
        QVERIFY(offline.message().contains(u"Internetverbindung"_s));
    }

    // Als Installationsprogramm dient ein kleines Skript, das seine Argumente aufschreibt.
    void fetchesChecksAndInstalls()
    {
        const QString seen = m_dir.filePath(u"argumente.txt"_s);
        const QByteArray program = "#!/bin/sh\necho \"$@\" > '" + seen.toUtf8() + "'\n";
        UpdateModel updates(u"0.2.0"_s, release(program, program), m_dir.filePath(u"ziel"_s));
        search(updates);
        QVERIFY(updates.canInstall());
        QVERIFY(!updates.install()); // noch nichts da
        QSignalSpy fetched(&updates, &UpdateModel::fetched);
        updates.fetch();
        QVERIFY(updates.fetching());
        QTRY_COMPARE(fetched.size(), 1);
        QVERIFY(updates.ready());
        QVERIFY(!updates.fetching());
        QVERIFY(!updates.failed());
        QCOMPARE(updates.progress(), 1.0);
#ifndef Q_OS_WIN
        QVERIFY(updates.install());
        QFile file(seen);
        QTRY_VERIFY(file.size() > 0);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll().trimmed(), "/SILENT /NORESTART /update=1");
#endif
    }

    void refusesWhatDoesNotMatch()
    {
        const QString folder = m_dir.filePath(u"verworfen"_s);
        UpdateModel updates(u"0.2.0"_s, release("falsch", "richtig"), folder);
        search(updates);
        QSignalSpy fetched(&updates, &UpdateModel::fetched);
        updates.fetch();
        QTRY_VERIFY(!updates.fetching());
        QVERIFY(updates.failed());
        QVERIFY2(updates.message().contains(u"beschädigt"_s), qPrintable(updates.message()));
        QVERIFY(!updates.ready());
        QVERIFY(!updates.install());
        QCOMPARE(fetched.size(), 0);
        QVERIFY(QDir(folder).isEmpty());

        // Datei nicht da: Fehler statt Absturz, danach geht ein neuer Versuch.
        QVERIFY(QFile::remove(m_dir.filePath(u"S.exe"_s)));
        updates.fetch();
        QTRY_VERIFY(!updates.fetching());
        QVERIFY(updates.failed());
        QVERIFY2(updates.message().contains(u"nicht geklappt"_s), qPrintable(updates.message()));
    }

    void canBeCancelled()
    {
        const QString folder = m_dir.filePath(u"abgebrochen"_s);
        UpdateModel updates(u"0.2.0"_s, release("x", "x"), folder);
        search(updates);
        updates.fetch();
        updates.cancel();
        QTRY_VERIFY(!updates.fetching());
        QVERIFY(!updates.failed());
        QVERIFY(!updates.ready());
        QVERIFY(QDir(folder).isEmpty());
    }

private:
    const QString github = u"https://github.com/CVC97/Hausverwaltung/releases/download/"_s;

    // Eine Veröffentlichung, deren Datei content enthält. Die Prüfsumme gehört zu expected.
    UpdateModel::Source release(const QByteArray &content, const QByteArray &expected)
    {
        QFile file(m_dir.filePath(u"S.exe"_s));
        if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size())
            qFatal("Datei nicht geschrieben");
        const QString json = uR"({"tag_name":"v0.3.0","assets":[{"browser_download_url":"%1",)"
                             uR"("digest":"sha256:%2"}]})"_s;
        const QByteArray sum = QCryptographicHash::hash(expected, QCryptographicHash::Sha256);
        return {answer(json.arg(QUrl::fromLocalFile(file.fileName()).toString(),
                                QString::fromLatin1(sum.toHex()))),
                QUrl::fromLocalFile(m_dir.path()).toString()};
    }

    // Statt GitHub antwortet eine Datei.
    QUrl answer(const QString &text)
    {
        QFile file(m_dir.filePath(u"antwort.json"_s));
        if (!file.open(QIODevice::WriteOnly) || file.write(text.toUtf8()) < 0)
            qFatal("Datei nicht geschrieben");
        return QUrl::fromLocalFile(file.fileName());
    }

    static void search(UpdateModel &updates)
    {
        updates.search();
        QVERIFY(updates.searching());
        QTRY_VERIFY(!updates.searching());
    }

    QTemporaryDir m_dir;
};

QTEST_GUILESS_MAIN(TestUpdate)
#include "tst_update.moc"
