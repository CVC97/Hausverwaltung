#include <QElapsedTimer>
#include <QGuiApplication>
#include <QPointingDevice>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QWheelEvent>

#include <memory>

using namespace Qt::StringLiterals;

class TestScroll : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        m_clock.start();
        QQmlComponent component(&m_engine);
        component.setData("import QtQuick\n"
                          "Flickable {\n"
                          "    id: page\n"
                          "    width: 400; height: 500; contentHeight: 3000\n"
                          "    boundsBehavior: Flickable.StopAtBounds\n"
                          "    property real step: wheel.step\n"
                          "    WheelScroll { id: wheel; flickable: page }\n"
                          "}",
                          QUrl::fromLocalFile(QStringLiteral(QML_DIR "/Test.qml")));
        m_page.reset(qobject_cast<QQuickItem *>(component.create()));
        QVERIFY2(m_page, qPrintable(component.errorString()));
        m_window.resize(400, 500);
        m_page->setParentItem(m_window.contentItem());
        m_window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&m_window));
        m_step = m_page->property("step").toDouble();
        QVERIFY(m_step > 0 && 10 * m_step < 2500); // sonst endet die Seite vorher
    }

    void everyNotchCounts_data()
    {
        QTest::addColumn<bool>("asTouchpad");
        QTest::newRow("mouse") << false;
        QTest::newRow("wayland") << true; // dort meldet Qt auch das Mausrad als Touchpad
    }

    void everyNotchCounts()
    {
        QFETCH(const bool, asTouchpad);
        m_device = asTouchpad ? &m_touchpad : QPointingDevice::primaryPointingDevice();
        for (int i = 0; i < 10; ++i) {
            turn(-120);
            QTest::qWait(20); // schneller, als eine Bewegung dauert
        }
        QTRY_COMPARE(contentY(), 10 * m_step);
        turn(120);
        QTRY_COMPARE(contentY(), 9 * m_step);
    }

    void swipingFollowsTheFingers()
    {
        m_device = &m_touchpad;
        turn(0, 0, Qt::ScrollBegin);
        for (int i = 0; i < 10; ++i) {
            turn(-180, -15, Qt::ScrollUpdate);
            QTest::qWait(16);
        }
        turn(0, 0, Qt::ScrollEnd);
        QCOMPARE(contentY(), 150.0);
    }

    void stopsAtBothEnds()
    {
        m_device = QPointingDevice::primaryPointingDevice();
        turn(120);
        QTest::qWait(200);
        QCOMPARE(contentY(), 0.0);
        for (int i = 0; i < 40; ++i)
            turn(-120);
        QTRY_COMPARE(contentY(), 2500.0);
        turn(120); // zu viel Gedrehtes muss man nicht erst zurückdrehen
        QTRY_COMPARE(contentY(), 2500.0 - m_step);
    }

private:
    double contentY() const { return m_page->property("contentY").toDouble(); }

    void turn(int delta, int pixels = 0, Qt::ScrollPhase phase = Qt::NoScrollPhase)
    {
        const QPointF position(200, 200);
        QWheelEvent event(position, m_window.mapToGlobal(position), {0, pixels}, {0, delta},
                          Qt::NoButton, Qt::NoModifier, phase, false,
                          Qt::MouseEventNotSynthesized, m_device);
        event.setTimestamp(static_cast<quint64>(m_clock.msecsSinceReference() + m_clock.elapsed()));
        QCoreApplication::sendEvent(&m_window, &event);
    }

    QPointingDevice m_touchpad{u"touchpad"_s, 1, QInputDevice::DeviceType::TouchPad,
                               QPointingDevice::PointerType::Finger,
                               QInputDevice::Capability::Scroll, 1, 0};
    const QPointingDevice *m_device = nullptr;
    QElapsedTimer m_clock;
    QQmlEngine m_engine;
    QQuickWindow m_window;
    std::unique_ptr<QQuickItem> m_page;
    double m_step = 0;
};

QTEST_MAIN(TestScroll)
#include "tst_scroll.moc"
