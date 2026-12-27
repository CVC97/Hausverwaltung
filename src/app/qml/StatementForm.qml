pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// Abrechnung eines Hauses für ein Jahr: erst die Kosten des Hauses, dann die Angaben je
// Mieter aus den Einzelabrechnungen des Messdienstes.
FormPage {
    id: form

    // Werte wie CostKey in Statement.h.
    readonly property int personsKey: 2
    readonly property int waterKey: 3
    readonly property int heatingKey: 4

    readonly property var source: itemId.length > 0 ? initial : model.defaults()

    // Eingaben. Die Felder schreiben direkt hinein; neu zugewiesen wird costs nur, wenn sich
    // die Zahl der Zeilen ändert, sonst verlöre das Feld beim Tippen den Fokus.
    property var costs: []
    property var entries: ({})
    property var usedKeys: []

    // Wasser hat einen eigenen Abschnitt und steht deshalb nicht in costs. waterPosition ist
    // seine Zeile in der fertigen Abrechnung, -1 = in diesem Haus nicht getrennt abgerechnet.
    property int waterPosition: -1
    property int waterCostKey: waterKey
    property string waterName
    property string waterAmount

    readonly property bool usesPersons: usedKeys.includes(personsKey)
    readonly property bool usesWater: usedKeys.includes(waterKey)
    readonly property bool usesHeating: usedKeys.includes(heatingKey)
    readonly property var tenants: model.tenants(yearField.text)

    function updateKeys() {
        usedKeys = costs.map(cost => cost.key).concat(waterPosition >= 0 ? [waterCostKey] : [])
    }

    function setWater(position: int, key: int) {
        waterPosition = position
        waterCostKey = key
        updateKeys()
        edited()
    }

    // Alle Posten in der Reihenfolge der fertigen Abrechnung.
    function allCosts(): var {
        const all = costs.slice()
        if (waterPosition >= 0)
            all.splice(waterPosition, 0, { name: waterName, key: waterCostKey,
                                           amount: waterAmount, isWater: true })
        return all
    }

    function setEntry(tenancyId: string, field: string, text: string) {
        const entry = entries[tenancyId] ?? {}
        entry[field] = text
        entries[tenancyId] = entry
        edited()
    }

    // Eingabetaste: weiter zum nächsten Feld statt speichern, weil hier viele Zahlen
    // hintereinander eingegeben werden. Erst nach dem letzten Feld wird gespeichert.
    function advance(input: Item) {
        let next = input.nextItemInFocusChain()
        while (next instanceof IconButton || next instanceof ChoiceButton)
            next = next.nextItemInFocusChain()
        if (next instanceof AppButton)
            save()
        else
            next.forceActiveFocus(Qt.TabFocusReason)
    }

    // Eine von mehreren Möglichkeiten; die gewählte ist gefüllt.
    component ChoiceButton: AppButton {
        Accessible.role: Accessible.RadioButton
        Accessible.checked: primary
    }

    // Zwei gleich breite Spalten. Ein Betrag nimmt immer genau eine davon ein, auch wenn
    // daneben nichts steht, damit seine Breite nicht vom Zufall abhängt.
    component TwoColumns: RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spacing
        uniformCellSizes: true
    }

    component EmptyColumn: Item {
        Layout.fillWidth: true
    }

    component CostRow: RowLayout {
        property Item nameInput
        property Item amountInput
    }

    title: itemId.length > 0 ? "Abrechnung bearbeiten" : "Abrechnung anlegen"
    maximumWidth: 900
    collect: () => ({
        year: yearField.text, costs: allCosts(), tenants: entries
    })

    Component.onCompleted: {
        const all = source.costs ?? []
        costs = all.filter(cost => !cost.isWater).map(cost =>
            ({ name: cost.name, key: cost.key, amount: cost.amount }))
        const water = all.find(cost => cost.isWater)
        waterPosition = all.findIndex(cost => cost.isWater)
        waterCostKey = water?.key ?? waterKey
        waterName = water?.name ?? "Wasser"
        waterAmount = water?.amount ?? ""
        const copy = {}
        for (const id in source.tenants ?? {})
            copy[id] = Object.assign({}, source.tenants[id])
        entries = copy
        updateKeys()
        yearField.input.forceActiveFocus()
    }

    TwoColumns {
        AppTextField {
            id: yearField
            objectName: "yearField"
            Layout.fillWidth: true
            label: "Jahr"
            text: form.source.year ?? ""
            onEdited: form.edited()
            onAccepted: form.advance(input)
        }

        EmptyColumn {}
    }

    FormSection {
        title: "Kosten des Hauses"
        hint: "„Verteilt nach“ legt fest, wie ein Posten auf die Mieter aufgeteilt wird. "
              + "„Messdienst“ heißt: Der Betrag je Mieter steht schon fertig in den "
              + "Einzelabrechnungen. Was noch fehlt, können Sie später ergänzen."
        actionText: "Weiteren Posten hinzufügen"
        onActionRequested: {
            form.costs = form.costs.concat([{ name: "", key: 1, amount: "" }])
            form.updateKeys()
            form.edited()
            const row = costRows.itemAt(costRows.count - 1) as CostRow
            row?.nameInput.forceActiveFocus()
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 12

        Repeater {
            id: costRows

            model: form.costs

            CostRow {
                id: costRow

                required property int index
                required property var modelData

                Layout.fillWidth: true
                spacing: 12
                nameInput: nameField.input
                amountInput: amountField.input

                AppTextField {
                    id: nameField
                    objectName: "costName" + costRow.index
                    Layout.fillWidth: true
                    label: costRow.index === 0 ? "Posten" : ""
                    description: "Posten"
                    text: costRow.modelData.name
                    onEdited: {
                        form.costs[costRow.index].name = text
                        form.edited()
                    }
                    onAccepted: form.advance(input)
                }

                ColumnLayout {
                    spacing: 8

                    Text {
                        visible: costRow.index === 0
                        text: "Verteilt nach"
                        color: Theme.text
                        font.pixelSize: Theme.fontNormal
                    }

                    AppComboBox {
                        objectName: "costKey" + costRow.index
                        Layout.preferredWidth: 230
                        Accessible.name: "Verteilt nach"
                        model: form.model.keys()
                        Component.onCompleted: currentIndex = indexOfValue(costRow.modelData.key)
                        onActivated: {
                            form.costs[costRow.index].key = currentValue
                            form.updateKeys()
                            form.edited()
                        }
                    }
                }

                AppTextField {
                    id: amountField
                    objectName: "costAmount" + costRow.index
                    Layout.preferredWidth: 150
                    label: costRow.index === 0 ? "Betrag in €" : ""
                    description: "Betrag in €"
                    text: costRow.modelData.amount
                    onEdited: {
                        form.costs[costRow.index].amount = text
                        form.edited()
                    }
                    // Die Namen stehen meist schon da, deshalb direkt zum nächsten Betrag.
                    onAccepted: {
                        const below = costRows.itemAt(costRow.index + 1) as CostRow
                        if (below)
                            below.amountInput.forceActiveFocus(Qt.TabFocusReason)
                        else
                            form.advance(input)
                    }
                }

                IconButton {
                    objectName: "costRemove" + costRow.index
                    Layout.alignment: Qt.AlignBottom
                    symbol: "remove"
                    text: "Posten entfernen"
                    onClicked: {
                        const remaining = form.costs.slice()
                        remaining.splice(costRow.index, 1)
                        form.costs = remaining
                        form.updateKeys()
                        form.edited()
                    }
                }
            }
        }
    }

    FormSection {
        title: "Wasser"
        hint: form.waterPosition < 0 ? "In diesem Haus wird kein Wasser abgerechnet." : ""
        symbol: form.waterPosition >= 0 ? "remove" : "plus"
        actionText: form.waterPosition >= 0 ? "In diesem Haus kein Wasser abrechnen"
                                            : "Wasser abrechnen"
        onActionRequested: form.setWater(form.waterPosition >= 0 ? -1 : form.costs.length,
                                         form.waterCostKey)
    }

    TwoColumns {
        visible: form.waterPosition >= 0

        AppTextField {
            objectName: "waterAmount"
            Layout.fillWidth: true
            label: "Kosten des Hauses in €"
            text: form.waterAmount
            onEdited: {
                form.waterAmount = text
                form.edited()
            }
            onAccepted: form.advance(input)
        }

        EmptyColumn {}
    }

    ColumnLayout {
        Layout.fillWidth: true
        visible: form.waterPosition >= 0
        spacing: 8

        Text {
            text: "Verteilt auf die Mieter nach"
            color: Theme.text
            font.pixelSize: Theme.fontNormal
        }

        TwoColumns {
            ChoiceButton {
                objectName: "waterByPersons"
                Layout.fillWidth: true
                text: "Personen"
                primary: form.waterCostKey === form.personsKey
                onClicked: form.setWater(form.waterPosition, form.personsKey)
            }

            ChoiceButton {
                objectName: "waterByVolume"
                Layout.fillWidth: true
                text: "Verbrauch in m³"
                primary: form.waterCostKey === form.waterKey
                onClicked: form.setWater(form.waterPosition, form.waterKey)
            }
        }

        // Immer so hoch wie der längere Text, damit beim Umschalten nichts darunter springt.
        Item {
            objectName: "waterHints"
            Layout.fillWidth: true
            Layout.topMargin: 4
            implicitHeight: Math.max(personsHint.implicitHeight, volumeHint.implicitHeight)

            Text {
                id: personsHint
                width: parent.width
                visible: form.waterCostKey === form.personsKey
                text: "Gerechnet wird mit der Personenzahl und den Tagen, die jeder Mieter im "
                      + "Jahr hier gewohnt hat. Mehr ist nicht einzugeben."
                color: Theme.textMuted
                font.pixelSize: Theme.fontNormal
                wrapMode: Text.WordWrap
            }

            Text {
                id: volumeHint
                width: parent.width
                visible: form.waterCostKey === form.waterKey
                text: "Bitte unten bei jedem Mieter den Verbrauch in m³ eintragen."
                color: Theme.textMuted
                font.pixelSize: Theme.fontNormal
                wrapMode: Text.WordWrap
            }
        }
    }

    FormSection {
        title: "Angaben je Mieter"
        hint: form.tenants.length === 0
              ? "In diesem Jahr ist in diesem Haus kein Mieter eingetragen."
              : "Vorauszahlungen sind die Beträge für das ganze Jahr in €. Gab es keine, tragen "
                + "Sie bitte 0 ein. Die Personenzahl steht beim Mieter und lässt sich dort über "
                + "„Bearbeiten“ ändern."
    }

    Repeater {
        model: form.tenants

        ColumnLayout {
            id: tenantRow

            required property int index
            required property var modelData
            readonly property var entry: form.entries[modelData.id] ?? ({})

            Layout.fillWidth: true
            Layout.topMargin: index > 0 ? 24 : 0 // Mieter deutlich voneinander trennen
            spacing: 20

            Text {
                Layout.fillWidth: true
                text: tenantRow.modelData.tenant + "  ·  " + tenantRow.modelData.place
                      + (form.usesPersons ? "  ·  " + tenantRow.modelData.persons : "")
                textFormat: Text.PlainText
                color: Theme.text
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontNormal
                font.weight: Font.DemiBold
            }

            TwoColumns {
                visible: form.usesHeating || form.usesWater

                AppTextField {
                    objectName: "heating" + tenantRow.index
                    Layout.fillWidth: true
                    visible: form.usesHeating
                    label: "Heizkosten in €"
                    text: tenantRow.entry.heating ?? ""
                    onEdited: form.setEntry(tenantRow.modelData.id, "heating", text)
                    onAccepted: form.advance(input)
                }

                AppTextField {
                    objectName: "water" + tenantRow.index
                    Layout.fillWidth: true
                    visible: form.usesWater
                    label: "Wasser in m³"
                    text: tenantRow.entry.water ?? ""
                    onEdited: form.setEntry(tenantRow.modelData.id, "water", text)
                    onAccepted: form.advance(input)
                }

                EmptyColumn {
                    visible: form.usesHeating !== form.usesWater
                }
            }

            TwoColumns {
                AppTextField {
                    objectName: "operatingPrepaid" + tenantRow.index
                    Layout.fillWidth: true
                    label: "Vorauszahlung Betriebskosten"
                    text: tenantRow.entry.operatingPrepaid ?? ""
                    onEdited: form.setEntry(tenantRow.modelData.id, "operatingPrepaid", text)
                    onAccepted: form.advance(input)
                }

                AppTextField {
                    objectName: "heatingPrepaid" + tenantRow.index
                    Layout.fillWidth: true
                    label: "Vorauszahlung Heizkosten"
                    text: tenantRow.entry.heatingPrepaid ?? ""
                    onEdited: form.setEntry(tenantRow.modelData.id, "heatingPrepaid", text)
                    onAccepted: form.advance(input)
                }
            }
        }
    }
}
