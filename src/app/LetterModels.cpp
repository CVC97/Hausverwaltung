#include "LetterModels.h"

#include "Format.h"
#include "IncomeModel.h"
#include "IncomeTable.h"
#include "Letter.h"
#include "WaterTable.h"

#include <QDir>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;

LandlordModel::LandlordModel(Database &database, QObject *parent)
    : ListModel(parent)
    , m_repository(database)
{
}

QVariantMap LandlordModel::values(const QString &)
{
    const auto landlord = m_repository.load();
    if (!landlord)
        return {};
    return {{u"name"_s, landlord->name},
            {u"street"_s, landlord->street},
            {u"postalCode"_s, landlord->postalCode},
            {u"city"_s, landlord->city},
            {u"phone"_s, landlord->phone},
            {u"fax"_s, landlord->fax},
            {u"email"_s, landlord->email},
            {u"bank"_s, landlord->bank},
            {u"iban"_s, Format::iban(landlord->iban)},
            {u"bic"_s, landlord->bic},
            {u"classic"_s, landlord->letter.classic},
            {u"qrCode"_s, landlord->letter.qrCode},
            {u"explanation"_s, landlord->letter.explanation},
            {u"paymentDays"_s, QString::number(landlord->letter.paymentDays)}};
}

std::optional<Landlord> LandlordModel::parse(const QVariantMap &values)
{
    const auto text = [&values](const QString &key) { return values.value(key).toString().trimmed(); };
    Landlord landlord{text(u"name"_s), text(u"street"_s), text(u"postalCode"_s), text(u"city"_s),
                      text(u"phone"_s), text(u"fax"_s), text(u"email"_s), text(u"bank"_s),
                      {}, text(u"bic"_s), {}};
    landlord.letter.classic = values.value(u"classic"_s).toBool();
    landlord.letter.qrCode = values.value(u"qrCode"_s).toBool();
    landlord.letter.explanation = values.value(u"explanation"_s).toBool();
    bool ok = false;
    landlord.letter.paymentDays = text(u"paymentDays"_s).toInt(&ok);
    if (!ok || landlord.letter.paymentDays < 1 || landlord.letter.paymentDays > 90) {
        setError(u"Das Zahlungsziel muss zwischen 1 und 90 Tagen liegen."_s);
        return std::nullopt;
    }
    if (const QString iban = text(u"iban"_s); !iban.isEmpty()) {
        const auto parsed = Format::parseIban(iban);
        if (!parsed) {
            setError(u"Die IBAN stimmt nicht. Vermutlich ist eine Ziffer falsch oder fehlt."_s);
            return std::nullopt;
        }
        landlord.iban = *parsed;
    }
    return landlord;
}

QString LandlordModel::save(const QVariantMap &values)
{
    const auto landlord = parse(values);
    if (!landlord)
        return {};
    if (!m_repository.save(*landlord)) {
        setError(m_repository.errorString());
        return {};
    }
    setError({});
    return u"1"_s;
}

QUrl LandlordModel::preview(const QVariantMap &values)
{
    const auto landlord = parse(values);
    if (!landlord)
        return {};
    const QString path = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
                             .filePath(u"Muster einer Abrechnung.pdf"_s);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || !Letter::sample(*landlord).writePdf(&file)
        || !file.commit()) {
        setError(u"Das Muster konnte nicht gespeichert werden. Falls es noch geöffnet ist, bitte "
                 u"zuerst schließen."_s);
        return {};
    }
    setError({});
    return QUrl::fromLocalFile(path);
}

LetterExporter::LetterExporter(Database &database, const BillingModel &billing,
                               const QString &folder, QObject *parent)
    : QObject(parent)
    , m_database(database)
    , m_landlord(database)
    , m_houses(database)
    , m_water(database)
    , m_billing(billing)
    , m_folder(folder)
{
}

QUrl LetterExporter::save(const QString &tenancyId)
{
    const Billing::Share *share = m_billing.share(tenancyId);
    if (!share)
        return fail(u"In diesem Jahr gibt es für den Mieter keine Abrechnung."_s);
    const auto landlord = m_landlord.load();
    if (!landlord)
        return fail(m_landlord.errorString());
    const auto house = this->house(m_billing.houseId());
    if (!house)
        return {};

    const Letter letter{*landlord, *house, m_billing.result(), *share, QDate::currentDate()};
    if (const QString problem = letter.problem(); !problem.isEmpty())
        return fail(problem);
    return write(letter.fileName(), [&letter](QIODevice *device) { return letter.writePdf(device); });
}

QUrl LetterExporter::saveWater(const QString &sheetId)
{
    const auto sheet = m_water.find(sheetId);
    const auto result = sheet ? m_water.evaluate(*sheet) : std::nullopt;
    if (!result)
        return fail(m_water.errorString());
    const auto house = this->house(sheet->houseId);
    if (!house)
        return {};
    const WaterTable table{*house, sheet->year, *result, QDate::currentDate()};
    return write(table.fileName(), [&table](QIODevice *device) { return table.writePdf(device); });
}

QUrl LetterExporter::saveIncome(const QString &houseId, const QString &month)
{
    QString error;
    const auto result = Income::load(m_database, houseId, IncomeModel::dayOf(month), error);
    if (!result)
        return fail(error);
    const auto house = this->house(houseId);
    if (!house)
        return {};
    const IncomeTable table{*house, *result, QDate::currentDate()};
    return write(table.fileName(), [&table](QIODevice *device) { return table.writePdf(device); });
}

std::optional<House> LetterExporter::house(const QString &id)
{
    const auto houses = m_houses.all();
    if (!houses) {
        fail(m_houses.errorString());
        return std::nullopt;
    }
    const auto house = std::find_if(houses->begin(), houses->end(),
                                    [&id](const House &h) { return h.id == id; });
    if (house == houses->end()) {
        fail(u"Das Haus ist nicht mehr vorhanden."_s);
        return std::nullopt;
    }
    return *house;
}

QUrl LetterExporter::write(const QString &fileName,
                           const std::function<bool(QIODevice *)> &writePdf)
{
    // Das Datum im Namen sorgt dafür, dass ein früher verschickter Brief erhalten bleibt.
    const QDir folder(m_folder);
    const QString path = folder.filePath(fileName);
    if (!folder.mkpath(u"."_s))
        return fail(u"Der Ordner %1 kann nicht angelegt werden."_s
                        .arg(QDir::toNativeSeparators(m_folder)));
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || !writePdf(&file) || !file.commit())
        return fail(u"Das PDF konnte nicht gespeichert werden. Falls es noch in einem anderen "
                    u"Programm geöffnet ist, dieses bitte zuerst schließen."_s);
    finish(QDir::toNativeSeparators(path), {});
    return QUrl::fromLocalFile(path);
}

QUrl LetterExporter::fail(const QString &message)
{
    finish({}, message);
    return {};
}

void LetterExporter::finish(const QString &path, const QString &error)
{
    m_savedPath = path;
    m_errorMessage = error;
    emit changed();
}
