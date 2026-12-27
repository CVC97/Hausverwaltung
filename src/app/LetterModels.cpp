#include "LetterModels.h"

#include "Format.h"
#include "Letter.h"

#include <QDir>
#include <QSaveFile>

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
            {u"bic"_s, landlord->bic}};
}

QString LandlordModel::save(const QVariantMap &values)
{
    const auto text = [&values](const QString &key) { return values.value(key).toString().trimmed(); };
    Landlord landlord{text(u"name"_s), text(u"street"_s), text(u"postalCode"_s), text(u"city"_s),
                      text(u"phone"_s), text(u"fax"_s), text(u"email"_s), text(u"bank"_s),
                      {}, text(u"bic"_s)};
    if (const QString iban = text(u"iban"_s); !iban.isEmpty()) {
        const auto parsed = Format::parseIban(iban);
        if (!parsed) {
            setError(u"Die IBAN stimmt nicht. Vermutlich ist eine Ziffer falsch oder fehlt."_s);
            return {};
        }
        landlord.iban = *parsed;
    }
    if (!m_repository.save(landlord)) {
        setError(m_repository.errorString());
        return {};
    }
    setError({});
    return u"1"_s;
}

LetterExporter::LetterExporter(Database &database, const BillingModel &billing,
                               const QString &folder, QObject *parent)
    : QObject(parent)
    , m_landlord(database)
    , m_houses(database)
    , m_billing(billing)
    , m_folder(folder)
{
}

QUrl LetterExporter::save(const QString &tenancyId)
{
    const auto fail = [this](const QString &message) {
        finish({}, message);
        return QUrl();
    };
    const Billing::Share *share = m_billing.share(tenancyId);
    if (!share)
        return fail(u"In diesem Jahr gibt es für den Mieter keine Abrechnung."_s);
    const auto landlord = m_landlord.load();
    if (!landlord)
        return fail(m_landlord.errorString());
    const auto houses = m_houses.all();
    if (!houses)
        return fail(m_houses.errorString());
    const auto house = std::find_if(houses->begin(), houses->end(), [this](const House &h) {
        return h.id == m_billing.houseId();
    });
    if (house == houses->end())
        return fail(u"Das Haus ist nicht mehr vorhanden."_s);

    const Letter letter{*landlord, *house, m_billing.result(), *share, QDate::currentDate()};
    if (const QString problem = letter.problem(); !problem.isEmpty())
        return fail(problem);

    // Das Datum im Namen sorgt dafür, dass ein früher verschickter Brief erhalten bleibt.
    const QDir folder(m_folder);
    const QString path = folder.filePath(letter.fileName());
    if (!folder.mkpath(u"."_s))
        return fail(u"Der Ordner %1 kann nicht angelegt werden."_s
                        .arg(QDir::toNativeSeparators(m_folder)));
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || !letter.writePdf(&file) || !file.commit())
        return fail(u"Das PDF konnte nicht gespeichert werden. Falls es noch in einem anderen "
                    "Programm geöffnet ist, dieses bitte zuerst schließen."_s);
    finish(QDir::toNativeSeparators(path), {});
    return QUrl::fromLocalFile(path);
}

void LetterExporter::finish(const QString &path, const QString &error)
{
    m_savedPath = path;
    m_errorMessage = error;
    emit changed();
}
