pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// Wasserstände eines Hauses für ein Jahr, aufgebaut wie die Liste des Auftraggebers: je
// Wohnung die Zähler, dahinter der neue Stand, der alte und der Verbrauch.
FormPage {
    id: form

    readonly property var source: itemId.length > 0 ? initial : model.defaults()
    readonly property var tenants: model.tenants(yearField.text)
    readonly property var vacantTexts: model.vacantTexts(yearField.text)
    // Letzter Stand des Vorjahres je Zähler.
    readonly property var previous: model.previous(itemId, yearField.text)

    // Stände als { <Zähler>: { <Mieter>: { start, end } } }. Die Felder schreiben direkt hinein;
    // revision zählt mit, damit sich davon Abhängiges erneuert.
    // Als Startwert statt in onCompleted, weil die Zeilen sonst vor den Ständen fertig wären.
    property var readings: {
        const copy = {}
        for (const meter of source.meters ?? [])
            copy[meter.id] = Object.assign({}, meter.readings)
        return copy
    }
    property int revision: 0

    readonly property string mainId: model.mainId()
    // Vergleich mit der Hauptwasseruhr, zählt beim Tippen mit.
    readonly property var mainCheck: {
        revision
        return model.mainCheck(collect())
    }
    readonly property bool showsMainCheck: (mainCheck.sum ?? "").length > 0
    property real numberWidth: 0 // Breite der längsten Wohnungsnummer

    function entry(meterId: string, tenancyId: string): var {
        return readings[meterId]?.[tenancyId] ?? ({})
    }

    function setReading(meterId: string, tenancyId: string, field: string, text: string) {
        const ofMeter = readings[meterId] ?? {}
        ofMeter[tenancyId] = Object.assign({}, ofMeter[tenancyId], { [field]: text })
        readings[meterId] = ofMeter
        ++revision
        edited()
    }

    function allMeters(): var {
        const all = []
        for (const rows of [mainRows, apartmentRows]) {
            for (let i = 0; i < rows.count; ++i)
                all.push(...((rows.itemAt(i) as ApartmentRow)?.meters ?? []))
        }
        return all.map(meter => Object.assign({}, meter, { readings: readings[meter.id] ?? {} }))
    }

    // Eingabetaste: weiter zum nächsten Feld, wie in der Abrechnung. Was schon ausgefüllt ist,
    // wird übersprungen, außer dem neuen Stand. Meist tippt man also nur eine Spalte.
    function advance(input: Item) {
        let next = input.nextItemInFocusChain()
        while (next instanceof IconButton
               || ((next.parent as SheetField)?.passOver && (next.parent as SheetField).text.length > 0))
            next = next.nextItemInFocusChain()
        if (next instanceof AppButton)
            save()
        else
            next.forceActiveFocus(Qt.TabFocusReason)
    }

    component SheetField: AppTextField {
        property bool passOver: true
    }

    component ApartmentRow: ColumnLayout {
        property var meters: []
        signal meterRequested()
    }

    component TenantBlock: ColumnLayout {
        property Item lastNameInput
    }

    component MeterRow: RowLayout {
        property Item nameInput
    }

    title: itemId.length > 0 ? "Wasserstände bearbeiten" : "Wasserstände anlegen"
    maximumWidth: 900
    collect: () => ({ year: yearField.text, meters: allMeters() })

    Component.onCompleted: yearField.input.forceActiveFocus()

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spacing
        uniformCellSizes: true

        AppTextField {
            id: yearField
            objectName: "yearField"
            Layout.fillWidth: true
            label: "Jahr"
            kind: InputRule.Year
            text: form.source.year ?? ""
            onEdited: form.edited()
            onAccepted: form.advance(input)
        }

        Item { Layout.fillWidth: true }
    }

    Text {
        Layout.fillWidth: true
        text: "Alle Stände in m³. Der alte Stand ist ausgefüllt, sobald er im Vorjahr oder beim "
              + "Vormieter eingetragen ist. Wurde ein Zähler getauscht, fügen Sie den neuen über "
              + "das Plus hinzu und lassen den alten in diesem Jahr noch stehen."
        color: Theme.textMuted
        font.pixelSize: Theme.fontNormal
        wrapMode: Text.WordWrap
    }

    // Die Zähler einer Wohnung. Die Hauptwasseruhr ist genauso aufgebaut, nur ohne Kopf, weil
    // dort schon die Überschrift des Abschnitts steht.
    Component {
        id: meterGroup

        ApartmentRow {
            id: apartmentRow

            required property int index
            required property var modelData
            readonly property bool isMain: modelData.id === form.mainId
            readonly property var tenants:
                form.tenants.filter(tenant => tenant.apartmentId === modelData.id)
            readonly property string key: isMain ? "Main" : index

            Layout.fillWidth: true
            spacing: Theme.fieldSpacing

            Component.onCompleted:
                meters = (form.source.meters ?? [])
                    .filter(meter => meter.apartmentId === modelData.id)
                    .map(meter => ({ id: meter.id, apartmentId: meter.apartmentId,
                                     name: meter.name, number: meter.number }))

            onMeterRequested: {
                meters = meters.concat([{ id: form.model.newMeterId(), apartmentId: modelData.id,
                                          name: "", number: "" }])
                form.edited()
                const first = blocks.itemAt(0) as TenantBlock
                first?.lastNameInput?.forceActiveFocus()
            }

            Repeater {
                id: blocks

                // Auch eine leere Wohnung hat Zähler, nur keine Stände.
                model: apartmentRow.tenants.length > 0
                       ? apartmentRow.tenants
                       : [{ id: "", startLabel: "", endLabel: "",
                            tenant: form.vacantTexts[apartmentRow.modelData.id] ?? "LEERSTAND",
                            place: apartmentRow.modelData.name + ", ganzes Jahr" }]

                TenantBlock {
                    id: block

                    required property int index
                    required property var modelData
                    readonly property bool rented: modelData.id.length > 0

                    Layout.fillWidth: true
                    visible: index === 0 || apartmentRow.meters.length > 0
                    spacing: 12
                    lastNameInput: (meterRows.itemAt(meterRows.count - 1) as MeterRow)?.nameInput ?? null

                    TenantHead {
                        Layout.bottomMargin: 12
                        visible: !apartmentRow.isMain
                        separated: block.index === 0
                        number: apartmentRow.modelData.number
                        name: block.modelData.tenant
                        place: block.modelData.place
                        numberWidth: form.numberWidth
                        onNumberImplicitWidthChanged:
                            form.numberWidth = Math.max(form.numberWidth, numberImplicitWidth)

                        // Zähler gehören zur Wohnung, deshalb nur einmal.
                        IconButton {
                            objectName: "meterAdd" + apartmentRow.key
                            visible: block.index === 0
                            symbol: "plus"
                            text: "Zähler für „" + apartmentRow.modelData.name + "“ hinzufügen"
                            onClicked: apartmentRow.meterRequested()
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: !apartmentRow.isMain && apartmentRow.meters.length === 0
                        text: "Für diese Wohnung ist kein Zähler eingetragen."
                        color: Theme.textMuted
                        font.pixelSize: Theme.fontNormal
                        wrapMode: Text.WordWrap
                    }

                    Repeater {
                        id: meterRows

                        model: apartmentRow.meters

                        MeterRow {
                            id: meterRow

                            required property int index
                            required property var modelData
                            readonly property string suffix:
                                apartmentRow.key + "_" + block.index + "_" + index
                            readonly property bool labelled: index === 0
                            // Was gilt, wenn kein alter Stand eingetragen ist: der des Vormieters,
                            // beim ersten Mieter der des Vorjahres.
                            readonly property string expected: {
                                form.revision
                                if (block.index === 0)
                                    return form.previous[modelData.id] ?? ""
                                const before = apartmentRow.tenants[block.index - 1]
                                return before ? form.entry(modelData.id, before.id).end ?? "" : ""
                            }
                            readonly property var consumption:
                                form.model.consumption(startField.text, endField.text)

                            // Name und Nummer stehen bei jedem Mieter, ändern lassen sie sich
                            // nur beim ersten. Die anderen ziehen nach.
                            function shared(key: string): string {
                                if (block.index === 0)
                                    return modelData[key]
                                form.revision
                                return apartmentRow.meters[index]?.[key] ?? ""
                            }

                            // Hält das Feld aktuell, solange dort nichts Eigenes steht.
                            function showExpected() {
                                if (!form.entry(modelData.id, block.modelData.id).start)
                                    startField.text = expected
                            }

                            onExpectedChanged: showExpected()

                            // Wer den alten Stand leert, bekommt wieder den abgelesenen.
                            Connections {
                                target: startField.input
                                function onFocusChanged() {
                                    if (!startField.input.focus)
                                        meterRow.showExpected()
                                }
                            }

                            Component.onCompleted: {
                                const entry = form.entry(modelData.id, block.modelData.id)
                                startField.text = entry.start || expected
                                endField.text = entry.end ?? ""
                            }

                            Layout.fillWidth: true
                            spacing: 12
                            nameInput: nameField.input

                            SheetField {
                                id: nameField
                                objectName: "meterName" + meterRow.suffix
                                Layout.fillWidth: true
                                Layout.preferredWidth: 100
                                enabled: block.index === 0
                                opacity: enabled ? 1 : 0.6
                                label: meterRow.labelled ? "Zähler" : ""
                                description: "Zähler"
                                text: meterRow.shared("name")
                                onEdited: {
                                    apartmentRow.meters[meterRow.index].name = text
                                    ++form.revision
                                    form.edited()
                                }
                                onAccepted: form.advance(input)
                            }

                            SheetField {
                                objectName: "meterNumber" + meterRow.suffix
                                Layout.fillWidth: true
                                Layout.preferredWidth: 100
                                enabled: block.index === 0
                                opacity: enabled ? 1 : 0.6
                                label: meterRow.labelled ? "Nummer" : ""
                                description: "Zählernummer"
                                text: meterRow.shared("number")
                                onEdited: {
                                    apartmentRow.meters[meterRow.index].number = text
                                    ++form.revision
                                    form.edited()
                                }
                                onAccepted: form.advance(input)
                            }

                            SheetField {
                                id: endField
                                objectName: "end" + meterRow.suffix
                                Layout.preferredWidth: 110
                                visible: block.rented
                                passOver: false
                                label: meterRow.labelled ? block.modelData.endLabel : ""
                                description: block.modelData.endLabel
                                kind: InputRule.Volume
                                onEdited: form.setReading(meterRow.modelData.id,
                                                          block.modelData.id, "end", text)
                                onAccepted: form.advance(input)
                            }

                            SheetField {
                                id: startField
                                objectName: "start" + meterRow.suffix
                                Layout.preferredWidth: 110
                                visible: block.rented
                                label: meterRow.labelled ? block.modelData.startLabel : ""
                                description: block.modelData.startLabel
                                kind: InputRule.Volume
                                onEdited: form.setReading(meterRow.modelData.id,
                                                          block.modelData.id, "start", text)
                                onAccepted: form.advance(input)
                            }

                            // Verbrauch, oder ein Hinweis mit Symbol, wenn er negativ wäre.
                            RowLayout {
                                Layout.alignment: Qt.AlignBottom
                                Layout.preferredWidth: 96
                                Layout.maximumWidth: 96
                                Layout.preferredHeight: Theme.controlHeight
                                visible: block.rented
                                spacing: 8

                                Rectangle {
                                    Layout.preferredWidth: 20
                                    Layout.preferredHeight: 20
                                    visible: meterRow.consumption.tooLow
                                    color: Theme.text

                                    Text {
                                        anchors.centerIn: parent
                                        text: "!"
                                        color: Theme.background
                                        font.pixelSize: 15
                                        font.weight: Font.DemiBold
                                    }
                                }

                                Text {
                                    objectName: "consumption" + meterRow.suffix
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignRight
                                    text: meterRow.consumption.tooLow ? "prüfen"
                                                                      : meterRow.consumption.text
                                    color: Theme.text
                                    font.pixelSize: Theme.fontNormal
                                }
                            }

                            // Der Platz bleibt auch bei weiteren Mietern frei, damit die Spalten
                            // untereinander stehen.
                            Item {
                                Layout.alignment: Qt.AlignBottom
                                Layout.preferredWidth: 48
                                Layout.preferredHeight: 48

                                IconButton {
                                    objectName: "meterRemove" + meterRow.suffix
                                    visible: block.index === 0
                                    symbol: "remove"
                                    text: "Zähler entfernen"
                                    onClicked: {
                                        const remaining = apartmentRow.meters.slice()
                                        remaining.splice(meterRow.index, 1)
                                        apartmentRow.meters = remaining
                                        form.edited()
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    FormSection {
        title: "Hauptwasseruhr"
        hint: "Zählt das Wasser für das ganze Haus. Unter „Stände je Mieter“ steht, wie viel davon "
              + "die Mieter zusammen verbraucht haben. Ein Rest ist normal, und die Abrechnung "
              + "ändert sich dadurch nicht."
        actionText: "Hauptwasseruhr hinzufügen"
        onActionRequested: (mainRows.itemAt(0) as ApartmentRow)?.meterRequested()
    }

    Repeater {
        id: mainRows

        model: [{ id: form.mainId, name: "", number: "" }]
        delegate: meterGroup
    }

    FormSection {
        title: "Stände je Mieter"
        hint: apartmentRows.count === 0 ? "In diesem Haus ist noch keine Wohnung angelegt." : ""
        pinnedItems: CheckLine {
            visible: form.showsMainCheck && form.pinsSections
            check: form.mainCheck
        }
    }

    Repeater {
        id: apartmentRows

        model: form.model.apartments()
        delegate: meterGroup
    }

    // In niedrigen Fenstern bleibt oben nichts stehen, dann steht der Vergleich am Ende.
    CheckLine {
        atEnd: true
        visible: form.showsMainCheck && !form.pinsSections
        check: form.mainCheck
    }
}
