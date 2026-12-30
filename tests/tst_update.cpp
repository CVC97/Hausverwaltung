#include "UpdateModel.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestUpdate : public QObject
{
    Q_OBJECT

private slots:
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
        const QString json = uR"({"tag_name":"%1","assets":[{"browser_download_url":"%2"}]})"_s;
        UpdateModel updates(u"0.2.0"_s, answer(json.arg(tag, url)));
        search(updates);
        QTEST(updates.newVersion(), "found");
        QCOMPARE(updates.download().isEmpty(), updates.newVersion().isEmpty());
        QVERIFY2(updates.message().contains(message), qPrintable(updates.message()));
    }

    void saysWhenItFails()
    {
        UpdateModel garbage(u"0.2.0"_s, answer(u"<html>"_s));
        search(garbage);
        QVERIFY(garbage.message().contains(u"unverständlich"_s));

        UpdateModel offline(u"0.2.0"_s, QUrl(u"http://127.0.0.1:1/"_s));
        search(offline);
        QVERIFY(offline.message().contains(u"Internetverbindung"_s));
    }

private:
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
