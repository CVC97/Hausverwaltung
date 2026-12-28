#include "InputRule.h"

#include <QDate>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;

// Tippt in ein echtes Eingabefeld, weil sich dort zeigt, ob Ergänztes und Abgelehntes stimmt.
class TestInput : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QQmlComponent component(&m_engine);
        component.setData("import QtQuick\nTextInput { focus: true }", {});
        m_input.reset(qobject_cast<QQuickItem *>(component.create()));
        QVERIFY2(m_input, qPrintable(component.errorString()));
        m_input->setParentItem(m_window.contentItem());
        m_window.show();
        m_window.requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(&m_window));
    }

    void cleanupTestCase() { m_input.reset(); }

    void typing_data()
    {
        QTest::addColumn<InputRule::Kind>("kind");
        QTest::addColumn<QString>("start");
        QTest::addColumn<QString>("keys"); // < löscht, L und R bewegen den Cursor
        QTest::addColumn<QString>("shown");
        QTest::addColumn<QString>("normalized");
        const auto add = [](InputRule::Kind kind, const char *start, const char *keys,
                            const char *shown, const char *normalized) {
            QTest::addRow("%d %s+%s", int(kind), start, keys)
                << kind << QString::fromUtf8(start) << QString::fromUtf8(keys)
                << QString::fromUtf8(shown) << QString::fromUtf8(normalized);
        };
        using R = InputRule;
        add(R::Date, "", "01042024", "01.04.2024", "01.04.2024");
        add(R::Date, "", "01.04.2024", "01.04.2024", "01.04.2024");
        add(R::Date, "", "1.4.2024", "1.4.2024", "01.04.2024");
        add(R::Date, "", "01,04,2024", "01.04.2024", "01.04.2024");
        add(R::Date, "", "abc1x.4-24", "1.4.24", "01.04.2024");
        add(R::Date, "", "1.4.99", "1.4.99", "01.04.1999");
        add(R::Date, "", "32", "3", "3");
        add(R::Date, "", "00", "0", "0");
        add(R::Date, "", "0113", "01.1", "01.1");
        add(R::Date, "", "010420245", "01.04.2024", "01.04.2024");
        add(R::Date, "", "01043024", "01.04.30", "01.04.2030");
        add(R::Date, "", "01<5", "01.5.", "01.5.");
        add(R::Date, "01.04.2024", "<<<<<<<5.2025", "01.5.2025", "01.05.2025");
        add(R::Date, "01.04.2024", "LLLLL<<12", "01.12.2024", "01.12.2024");
        add(R::Date, "01.04.2024", "LLLLL<<13", "01.1.2024", "01.01.2024");
        add(R::Date, "01.04.2024", "LLLLLLL<<<15.", "15.04.2024", "15.04.2024");
        add(R::Date, "01.04.2024", "<<<<<<<<<<", "", "");
        add(R::Month, "", "112026", "11.2026", "11.2026");
        add(R::Month, "", "1.2026", "1.2026", "01.2026");
        add(R::Month, "", "4,26", "4.26", "04.2026");
        add(R::Month, "", "13", "1", "1");
        add(R::Month, "11.2026", "LLLLL<<12", "12.2026", "12.2026");
        add(R::Year, "", "2025", "2025", "2025");
        add(R::Year, "", "a20256", "2025", "2025");
        add(R::Year, "", "3", "", "");
        add(R::Count, "", "x2-", "2", "2");
        add(R::Count, "", "123", "12", "12");
        add(R::Number, "", "a01052", "0105", "105");
        add(R::Money, "", "1.234,567", "1.234,56", "1.234,56");
        add(R::Money, "", "1234.5e", "1234.5", "1.234,50");
        add(R::Money, "", "-12,", "12,", "12,00");
        add(R::Money, "1.234,56", "LLLL5", "1.2354,56", "12.354,56");
        add(R::Money, "1.234,56", "<<<<<<<<", "", "");
        add(R::Area, "", "72,505", "72,50", "72,50");
        add(R::Area, "", "72.5", "72.5", "72,50");
        add(R::Volume, "", "8.5", "8,5", "8,5");
        add(R::Volume, "", "2,2345", "2,234", "2,234");
    }

    void typing()
    {
        QFETCH(InputRule::Kind, kind);
        QFETCH(QString, start);
        QFETCH(QString, keys);
        QFETCH(QString, shown);
        QFETCH(QString, normalized);
        const auto rule = use(kind, start);
        for (const QChar key : std::as_const(keys)) {
            if (key == u'<')
                QTest::keyClick(&m_window, Qt::Key_Backspace);
            else if (key == u'L')
                QTest::keyClick(&m_window, Qt::Key_Left);
            else
                QTest::keyClick(&m_window, key.toLatin1());
        }
        QCOMPARE(m_input->property("text").toString(), shown);
        QCOMPARE(rule->normalized(shown), normalized);
        QCOMPARE(rule->normalized(normalized), normalized);
    }

    void pastedUnitsAreRemoved()
    {
        const auto paste = [this](InputRule::Kind kind, const QString &text) {
            const auto rule = use(kind, {});
            QMetaObject::invokeMethod(m_input.get(), "insert", 0, text);
            return m_input->property("text").toString();
        };
        QCOMPARE(paste(InputRule::Money, u"1.234,56 €"_s), u"1.234,56"_s);
        QCOMPARE(paste(InputRule::Area, u" 72,5 m²"_s), u"72,5"_s);
        QCOMPARE(paste(InputRule::Volume, u"412 m³"_s), u"412"_s);
        QCOMPARE(paste(InputRule::Volume, u"1.234"_s), QString()); // mehrdeutig
        QCOMPARE(paste(InputRule::Money, u"-5,00"_s), QString()); // nie zu 5,00 machen
        QCOMPARE(paste(InputRule::Date, u" 1.4.2024 "_s), u"1.4.2024"_s);
        QCOMPARE(paste(InputRule::Date, u"2024-04-01"_s), QString());
    }

    void problemsAreNamed()
    {
        const auto problem = [this](InputRule::Kind kind, const QString &text) {
            return use(kind, {})->problem(text);
        };
        QCOMPARE(problem(InputRule::Date, u"31.02.2024"_s), u"Dieses Datum gibt es nicht"_s);
        QCOMPARE(problem(InputRule::Date, u"29.02.2023"_s), u"Dieses Datum gibt es nicht"_s);
        QCOMPARE(problem(InputRule::Date, u"01.04."_s), u"Das Datum ist unvollständig"_s);
        QCOMPARE(problem(InputRule::Date, u"29.02.24"_s), QString());
        QCOMPARE(problem(InputRule::Date, {}), QString());
        QCOMPARE(problem(InputRule::Month, u"11.20"_s), QString());
        QCOMPARE(problem(InputRule::Month, u"11."_s), u"Der Monat ist unvollständig"_s);
        QCOMPARE(problem(InputRule::Year, u"202"_s), u"Bitte vierstellig"_s);
        QCOMPARE(problem(InputRule::Money, u"12,"_s), QString());
        QVERIFY(!problem(InputRule::Area, u"0"_s).isEmpty());
    }

private:
    // Die Regel wird vom Feld gelöst, sobald sie endet.
    std::unique_ptr<InputRule> use(InputRule::Kind kind, const QString &text)
    {
        m_input->setProperty("validator", QVariant::fromValue<QValidator *>(nullptr));
        auto rule = std::make_unique<InputRule>();
        rule->setProperty("kind", kind);
        m_input->setProperty("text", text);
        m_input->setProperty("validator", QVariant::fromValue<QValidator *>(rule.get()));
        m_input->setProperty("cursorPosition", int(text.size()));
        return rule;
    }

    QQmlEngine m_engine;
    QQuickWindow m_window;
    std::unique_ptr<QQuickItem> m_input;
};

QTEST_MAIN(TestInput)
#include "tst_input.moc"
