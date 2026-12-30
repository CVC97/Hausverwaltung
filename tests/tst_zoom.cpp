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

class TestZoom : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        QQmlComponent component(&m_engine);
        component.setData("import QtQuick\n"
                          "import QtQuick.Templates as T\n"
                          "Window {\n"
                          "    id: window\n"
                          "    width: 700; height: 600; visible: true\n"
                          "    property alias zoom: zoom\n"
                          "    property alias menu: menu\n"
                          "    property alias dialog: dialog\n"
                          "    property alias button: button\n"
                          "    property alias page: page\n"
                          "    Zoom {\n"
                          "        id: zoom\n"
                          "        window: window\n"
                          "        screenSize: Qt.size(2560, 1440)\n"
                          "        minimumSize: Qt.size(400, 300)\n"
                          "        onRequested: percent => chosen = percent\n"
                          "        Flickable {\n"
                          "            id: page\n"
                          "            anchors.fill: parent\n"
                          "            contentHeight: 5000\n"
                          "            WheelScroll { flickable: page }\n"
                          "        }\n"
                          "        Item {\n"
                          "            id: button\n"
                          "            anchors.right: parent.right\n"
                          "            width: 48; height: 48\n"
                          "            T.Popup {\n"
                          "                id: menu\n"
                          "                y: 60; width: 300; height: 200; margins: 8\n"
                          "                background: Item {}\n"
                          "            }\n"
                          "        }\n"
                          "    }\n"
                          "    T.Popup {\n"
                          "        id: dialog\n"
                          "        parent: T.Overlay.overlay\n"
                          "        anchors.centerIn: parent\n"
                          "        width: 400; height: 200\n"
                          "        background: Item {}\n"
                          "    }\n"
                          "}",
                          QUrl::fromLocalFile(QStringLiteral(QML_DIR "/Test.qml")));
        m_window.reset(qobject_cast<QQuickWindow *>(component.create()));
        QVERIFY2(m_window, qPrintable(component.errorString()));
        m_zoom = child<QQuickItem>("zoom");
        QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
    }

    void fitsTheScreen_data()
    {
        QTest::addColumn<QSizeF>("screen");
        QTest::addColumn<int>("percent");
        QTest::newRow("2560x1440") << QSizeF(2560, 1440) << 100;
        QTest::newRow("4K") << QSizeF(3840, 2160) << 100;
        QTest::newRow("Full HD") << QSizeF(1920, 1080) << 80;
        QTest::newRow("Full HD, Windows 125 %") << QSizeF(1536, 864) << 70;
        QTest::newRow("Full HD, Windows 150 %") << QSizeF(1280, 720) << 70;
        QTest::newRow("tiny") << QSizeF(800, 600) << 70;
    }

    void fitsTheScreen()
    {
        QFETCH(const QSizeF, screen);
        m_zoom->setProperty("screenSize", screen);
        QTEST(percent(), "percent");
    }

    void neverMoreThanFits()
    {
        m_zoom->setProperty("minimumSize", QSizeF(500, 300));
        m_zoom->setProperty("chosen", 150);
        QCOMPARE(percent(), 140); // 700 Pixel breit
        QVERIFY(!m_zoom->property("canGrow").toBool());
        m_window->resize(450, 600);
        QTRY_COMPARE(percent(), 90);
        m_window->resize(790, 640); // die Wahl ist nicht vergessen
        QTRY_COMPARE(percent(), 150);
        QCOMPARE(m_window->size(), QSize(790, 640));
    }

    void stepsAndLimits()
    {
        QMetaObject::invokeMethod(m_zoom, "shrink");
        QCOMPARE(percent(), 90);
        for (int i = 0; i < 20; ++i)
            QMetaObject::invokeMethod(m_zoom, "shrink");
        QCOMPARE(percent(), 50);
        QVERIFY(!m_zoom->property("canShrink").toBool());
        for (int i = 0; i < 20; ++i)
            QMetaObject::invokeMethod(m_zoom, "grow");
        QCOMPARE(percent(), 150);
        QVERIFY(!m_zoom->property("canGrow").toBool());
        QMetaObject::invokeMethod(m_zoom, "reset");
        QCOMPARE(percent(), 100);
    }

    void popupsStayInPlace_data()
    {
        QTest::addColumn<int>("zoom");
        for (const int zoom : {50, 70, 100, 150})
            QTest::addRow("%d %%", zoom) << zoom;
    }

    void popupsStayInPlace()
    {
        QFETCH(const int, zoom);
        const double factor = zoom / 100.0;
        m_zoom->setProperty("chosen", zoom);
        QMetaObject::invokeMethod(child<QObject>("menu"), "open");
        QMetaObject::invokeMethod(child<QObject>("dialog"), "open");
        checkPopups(factor);
        m_window->resize(790, 640);
        QTRY_COMPARE(m_window->size(), QSize(790, 640));
        checkPopups(factor);
        // Auch während sie offen sind.
        m_zoom->setProperty("chosen", 80);
        checkPopups(0.8);
    }

    void controlAndWheel()
    {
        auto *page = child<QQuickItem>("page");
        turn(-120, Qt::ControlModifier);
        QCOMPARE(percent(), 90);
        for (int i = 0; i < 4; ++i)
            turn(30, Qt::ControlModifier); // Touchpad: vier Teile sind eine Raste
        QCOMPARE(percent(), 100);
        QTest::qWait(200);
        QCOMPARE(page->property("contentY").toDouble(), 0.0);
        turn(-120, Qt::NoModifier);
        QCOMPARE(percent(), 100);
        QTRY_VERIFY(page->property("contentY").toDouble() > 100);
    }

    void swipingFollowsTheFingers()
    {
        m_zoom->setProperty("chosen", 50);
        turn(-180, Qt::NoModifier, -15);
        QCOMPARE(child<QQuickItem>("page")->property("contentY").toDouble(), 30.0);
    }

private:
    template<typename T>
    T *child(const char *name) const
    {
        return qobject_cast<T *>(m_window->property(name).value<QObject *>());
    }

    int percent() const { return m_zoom->property("percent").toInt(); }

    // Wo etwas im Fenster zu sehen ist, in Pixeln des Fensters.
    static QRectF shown(const QQuickItem *item)
    {
        return item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
    }

    void checkPopups(double factor)
    {
        const auto background = [this](const char *popup) {
            return child<QObject>(popup)->property("background").value<QQuickItem *>();
        };
        const double right = m_window->width();
        const double bottom = m_window->height();
        QTRY_VERIFY(near(shown(child<QQuickItem>("button")),
                         QRectF(right - 48 * factor, 0, 48 * factor, 48 * factor)));
        QTRY_VERIFY(near(shown(background("menu")),
                         QRectF(right - 308 * factor, 60 * factor, 300 * factor, 200 * factor)));
        QTRY_VERIFY(near(shown(background("dialog")),
                         QRectF(right / 2 - 200 * factor, bottom / 2 - 100 * factor,
                                400 * factor, 200 * factor)));
    }

    // Qt rundet die Plätze auf ganze Pixel.
    static bool near(const QRectF &a, const QRectF &b)
    {
        const QMarginsF gap(a.left() - b.left(), a.top() - b.top(), a.right() - b.right(),
                            a.bottom() - b.bottom());
        const bool ok = qMax(qMax(qAbs(gap.left()), qAbs(gap.top())),
                             qMax(qAbs(gap.right()), qAbs(gap.bottom()))) <= 1.0;
        if (!ok)
            qInfo() << a << "statt" << b;
        return ok;
    }

    void turn(int delta, Qt::KeyboardModifiers modifiers, int pixels = 0)
    {
        const QPointF position(200, 200);
        QWheelEvent event(position, m_window->mapToGlobal(position), {0, pixels}, {0, delta},
                          Qt::NoButton, modifiers, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(m_window.get(), &event);
    }

    QQmlEngine m_engine;
    std::unique_ptr<QQuickWindow> m_window;
    QQuickItem *m_zoom = nullptr;
};

QTEST_MAIN(TestZoom)
#include "tst_zoom.moc"
