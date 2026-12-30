#include "BackupModel.h"
#include "ConflictModel.h"
#include "Database.h"
#include "IncomeModel.h"
#include "LetterModels.h"
#include "Models.h"
#include "NavigationModel.h"
#include "StatementModels.h"
#include "UpdateModel.h"
#include "WaterModel.h"

#include <QCommandLineParser>
#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QLocale>
#include <QOperatingSystemVersion>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace {

const QString databaseName = u"hausverwaltung.sqlite"_s;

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

// Bis Dezember 2026 hieß das Programm „Nebenkostenabrechnung“. Übernimmt dessen Daten, damit
// es nach der Umbenennung nicht leer startet. Ergebnis: Fehlermeldung oder leer.
QString adoptOldNames(const QDir &dataDir, bool isDefaultDir)
{
    const QString oldDir = QDir::cleanPath(dataDir.filePath(u"../Nebenkostenabrechnung"_s));
    if (isDefaultDir && !dataDir.exists() && QDir(oldDir).exists()
        && !QDir().rename(oldDir, dataDir.path()))
        return u"Die bisherigen Daten lassen sich nicht übernehmen. Bitte schließen Sie die alte "
               u"Version des Programms und starten Sie dieses noch einmal.\n\nOrdner: %1"_s
            .arg(QDir::toNativeSeparators(oldDir));

    const QString oldFile = dataDir.filePath(u"nebenkosten.sqlite"_s);
    const QString newFile = dataDir.filePath(databaseName);
    if (!QFile::exists(oldFile) || QFile::exists(newFile))
        return {};
    // Das Journal gehört zur Datenbank: Ohne es ginge ein unterbrochener Vorgang verloren.
    const QString journal = u"-journal"_s;
    if (QFile::exists(oldFile + journal) && !QFile::rename(oldFile + journal, newFile + journal))
        return u"Die Datei %1 lässt sich nicht umbenennen."_s.arg(oldFile + journal);
    if (!QFile::rename(oldFile, newFile))
        return u"Die Datei %1 lässt sich nicht umbenennen."_s.arg(oldFile);
    return {};
}

} // namespace

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(u"Hausverwaltung"_s);
    QCoreApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    QLocale::setDefault(QLocale(QLocale::German, QLocale::Germany));

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption dataDirOption(
        u"data-dir"_s, u"Ordner für Datenbank und Einstellungen."_s, u"Ordner"_s,
        QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
            + u"/Hausverwaltung"_s);
    const QCommandLineOption screenshotOption(
        u"screenshot"_s, u"Bilder der Oberfläche speichern und beenden."_s, u"Ordner"_s);
    parser.addOptions({dataDirOption, screenshotOption});
    parser.process(app);

    loadFont();
    QGuiApplication::setWindowIcon(QIcon(u":/logo/logo.png"_s));

    const QDir dataDir(QDir(parser.value(dataDirOption)).absolutePath());
    QString startupError = adoptOldNames(dataDir, !parser.isSet(dataDirOption));
    Database database;
    HouseModel houses(database);
    ApartmentModel apartments(database);
    TenancyModel tenancies(database);
    StatementModel statements(database);
    BillingModel billing(database);
    WaterModel water(database);
    IncomeModel incomes(database);
    ConflictModel conflicts(database);
    LandlordModel landlord(database);
    // Mit eigenem Datenordner bleiben auch die PDFs dort, statt bei den echten zu landen.
    const QDir documents(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    LetterExporter letters(database, billing,
                           parser.isSet(dataDirOption)
                               ? dataDir.filePath(u"Abrechnungen"_s)
                               : documents.filePath(u"Nebenkostenabrechnungen"_s));
    NavigationModel navigation(database);
    // Nur für Windows gibt es ein Installationsprogramm.
    const QDir temporary(QStandardPaths::writableLocation(QStandardPaths::TempLocation));
    UpdateModel updates(
        QCoreApplication::applicationVersion(),
        {QUrl(u"https://api.github.com/repos/CVC97/Hausverwaltung/releases/latest"_s),
         u"https://github.com/CVC97/Hausverwaltung/releases/download/"_s},
        QOperatingSystemVersion::currentType() == QOperatingSystemVersion::Windows
            ? temporary.filePath(u"Hausverwaltung-Update"_s)
            : QString());
    if (QFile changelog(u":/CHANGELOG.md"_s); changelog.open(QIODevice::ReadOnly))
        updates.setChangelog(QString::fromUtf8(changelog.readAll()));
    QSettings settings(dataDir.filePath(u"einstellungen.ini"_s), QSettings::IniFormat);
    BackupStore backupStore(database, dataDir.filePath(databaseName),
                            dataDir.filePath(u"Sicherungen"_s));
    BackupModel backups(backupStore, settings);
    if (!startupError.isEmpty())
        qWarning() << startupError;
    else if (!dataDir.mkpath(u"."_s))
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
        {u"water"_s, QVariant::fromValue(&water)},
        {u"incomes"_s, QVariant::fromValue(&incomes)},
        {u"conflicts"_s, QVariant::fromValue(&conflicts)},
        {u"landlord"_s, QVariant::fromValue(&landlord)},
        {u"letters"_s, QVariant::fromValue(&letters)},
        {u"backups"_s, QVariant::fromValue(&backups)},
        {u"navigation"_s, QVariant::fromValue(&navigation)},
        {u"updates"_s, QVariant::fromValue(&updates)},
        {u"startupError"_s, startupError},
        {u"settingsFile"_s, QUrl::fromLocalFile(dataDir.filePath(u"einstellungen.ini"_s))},
    });
    engine.loadFromModule("Hausverwaltung", "Main");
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
