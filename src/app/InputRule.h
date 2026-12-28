#pragma once

#include <QValidator>
#include <qqmlregistration.h>

// Lässt in einem Eingabefeld nur zu, was eine gültige Angabe werden kann. Gelöscht werden darf
// immer, auch wenn das Übrige für sich keinen Sinn ergibt. Was sich erst am Ende zeigt
// (31.02.), meldet problem() beim Verlassen des Feldes.
class InputRule : public QValidator
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Kind kind MEMBER m_kind NOTIFY kindChanged)

public:
    enum Kind {
        Text,   // alles
        Date,   // „01.04.2024“; Punkte werden ergänzt
        Month,  // „11.2026“, ebenso
        Year,   // vierstellig
        Count,  // ganze Zahl bis 99
        Number, // Nummer einer Wohnung, ganze Zahl bis 9999
        Money,  // „1.234,56“
        Area,   // „72,50“
        Volume, // „2,2“
    };
    Q_ENUM(Kind)

    explicit InputRule(QObject *parent = nullptr) : QValidator(parent) {}

    // Meldet nie Intermediate: Sonst täte die Eingabetaste bei halben Angaben einfach nichts.
    State validate(QString &input, int &pos) const override;

    // Einheitliche Schreibweise, z. B. „1.4.24“ → „01.04.2024“. Ungültiges bleibt, wie es ist.
    Q_INVOKABLE QString normalized(const QString &text) const;

    // Kurzer Hinweis für ein ungültiges Feld, sonst leer. Leere Felder sind nie ungültig.
    Q_INVOKABLE QString problem(const QString &text) const;

signals:
    void kindChanged();

private:
    bool accept(QString &input, int &pos) const;

    Kind m_kind = Text;
    mutable QString m_previous; // zuletzt erlaubter Text, um Löschen von Tippen zu unterscheiden
};
