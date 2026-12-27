#include "BackupModel.h"
#include "Database.h"
#include "LetterModels.h"
#include "Models.h"
#include "NavigationModel.h"
#include "StatementModels.h"

#include <QCommandLineParser>
#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace {

void loadFont()
{
    for (const QString &file : {u":/fonts/Inter-Regular.otf"_s, u":/fonts/Inter-SemiBold.otf"_s}) {
        if (QFontDatabase::addApplicationFont(file) < 0)
            qWarning() << "Schriftart konnte nicht geladen werden:" << file;
    }
    QGuiApplication::setFont(QFont(u"Inter"_s));
}

// Speichert je ein Bild im dunklen und hellen Modus und beendet das Programm.
// Damit prüfen die Tests, ob die Oberfläche fehlerfrei startet, auch unter Windows.
void takeScreenshots(QQuickWindow *window, const QString &directory, const bool &hadWarnings)
{
    QTimer::singleShot(500, window, [window, directory, &hadWarnings] {
        bool ok = QDir().mkpath(directory);
        for (const bool dark : {true, false}) {
            window->setProperty("dark", dark);
            QCoreApplication::processEvents();
            const QString name = dark ? u"dunkel.png"_s : u"hell.png"_s;
            ok = window->grabWindow().save(QDir(directory).filePath(name)) && ok;
        }
        QCoreApplication::exit(ok && !hadWarnings ? 0 : 1);
    });
}

} // namespace

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(u"Nebenkostenabrechnung"_s);
    QCoreApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    QLocale::setDefault(QLocale(QLocale::German, QLocale::Germany));

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption dataDirOption(
        u"data-dir"_s, u"Ordner für Datenbank und Einstellungen."_s, u"Ordner"_s,
        QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
            + u"/Nebenkostenabrechnung"_s);
    const QCommandLineOption screenshotOption(
        u"screenshot"_s, u"Bilder der Oberfläche speichern und beenden."_s, u"Ordner"_s);
    parser.addOptions({dataDirOption, screenshotOption});
    parser.process(app);

    loadFont();
    QGuiApplication::setWindowIcon(QIcon(u":/logo/logo.png"_s));

    const QDir dataDir(QDir(parser.value(dataDirOption)).absolutePath());
    Database database;
    HouseModel houses(database);
    ApartmentModel apartments(database);
    TenancyModel tenancies(database);
    StatementModel statements(database);
    BillingModel billing(database);
    LandlordModel landlord(database);
    // Mit eigenem Datenordner bleiben auch die PDFs dort, statt bei den echten zu landen.
    const QDir documents(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    LetterExporter letters(database, billing,
                           parser.isSet(dataDirOption)
                               ? dataDir.filePath(u"Abrechnungen"_s)
                               : documents.filePath(u"Nebenkostenabrechnungen"_s));
    NavigationModel navigation(database);
    QSettings settings(dataDir.filePath(u"einstellungen.ini"_s), QSettings::IniFormat);
    BackupStore backupStore(database, dataDir.filePath(u"nebenkosten.sqlite"_s),
                            dataDir.filePath(u"Sicherungen"_s));
    BackupModel backups(backupStore, settings);
    QString startupError;
    if (!dataDir.mkpath(u"."_s))
        startupError = u"Der Ordner %1 kann nicht angelegt werden."_s.arg(dataDir.path());
    else if (!backupStore.open())
        startupError = backupStore.errorString();
    else if (!houses.load())
        startupError = houses.errorMessage();

    if (startupError.isEmpty()) {
        backups.backUpQuietly();
        QObject::connect(&app, &QCoreApplication::aboutToQuit, &backups,
                         &BackupModel::backUpQuietly);
    }

    QQmlApplicationEngine engine;
    bool hadWarnings = false;
    QObject::connect(&engine, &QQmlEngine::warnings, &app, [&hadWarnings] { hadWarnings = true; });
    engine.setInitialProperties({
        {u"houses"_s, QVariant::fromValue(&houses)},
        {u"apartments"_s, QVariant::fromValue(&apartments)},
        {u"tenancies"_s, QVariant::fromValue(&tenancies)},
        {u"statements"_s, QVariant::fromValue(&statements)},
        {u"billing"_s, QVariant::fromValue(&billing)},
        {u"landlord"_s, QVariant::fromValue(&landlord)},
        {u"letters"_s, QVariant::fromValue(&letters)},
        {u"backups"_s, QVariant::fromValue(&backups)},
        {u"navigation"_s, QVariant::fromValue(&navigation)},
        {u"startupError"_s, startupError},
        {u"settingsFile"_s, QUrl::fromLocalFile(dataDir.filePath(u"einstellungen.ini"_s))},
    });
    engine.loadFromModule("Nebenkosten", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;

    if (parser.isSet(screenshotOption)) {
        if (!startupError.isEmpty())
            return 1;
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        takeScreenshots(window, parser.value(screenshotOption), hadWarnings);
    }
    return QGuiApplication::exec();
}
