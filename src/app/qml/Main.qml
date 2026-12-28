pragma ComponentBehavior: Bound
import QtCore
import QtQuick
import QtQuick.Layouts

Window {
    id: window

    required property var houses
    required property var apartments
    required property var tenancies
    required property var statements
    required property var billing
    required property var conflicts
    required property var landlord
    required property var letters
    required property var backups
    required property var navigation
    required property string startupError
    required property url settingsFile

    property alias dark: settings.dark

    // Besuchte Orte für Zurück und Vorwärts, siehe at(). Formulare sind keine Orte, sie
    // liegen über dem aktuellen.
    property var history: [at()]
    property int position: 0

    // Worum es auf dem Bildschirm geht; bei einem Formular kann das ein anderer Ort sein.
    property var house: ({})
    property var apartment: ({})
    property var tenancy: ({})
    property bool inConflicts: false
    property var years: [] // Abrechnungen des Hauses oder des Mieters
    property string statementId // geöffnete Abrechnung
    readonly property string year: years.find(entry => entry.id === statementId)?.text ?? ""

    // Offenes Formular. editId ist leer, wenn etwas neu angelegt wird.
    property bool onForm: false
    property string formTitle
    property string editId

    readonly property var path: {
        const result = [{ text: "Alle Häuser", place: at() }]
        if (house.id)
            result.push({ text: house.name, place: at(house.id) })
        if (apartment.id)
            result.push({ text: apartment.name, place: at(house.id, apartment.id) })
        if (tenancy.id)
            result.push({ text: tenancy.tenant, place: at(house.id, apartment.id, tenancy.id) })
        else if (year.length > 0)
            result.push({ text: "Abrechnung " + year, place: at(house.id, "", "", statementId) })
        if (inConflicts)
            result.push({ text: "Konflikte", place: atConflicts() })
        if (onForm)
            result.push({ text: formTitle })
        return result
    }

    // --- Orte ---

    // Ein Ort: die Übersicht (alles leer), ein Haus, eine Wohnung, ein Mieter oder die
    // Abrechnung eines Hauses. Bei einem Mieter wählt statementId das Jahr; leer = das neueste.
    function at(houseId = "", apartmentId = "", tenancyId = "", statementId = ""): var {
        return { houseId, apartmentId, tenancyId, statementId, conflicts: false }
    }

    // Die Liste der Konflikte gehört zu keinem Haus.
    function atConflicts(): var {
        return Object.assign(at(), { conflicts: true })
    }

    function samePlace(a: var, b: var): bool {
        return a.houseId === b.houseId && a.apartmentId === b.apartmentId
                && a.tenancyId === b.tenancyId && a.statementId === b.statementId
                && a.conflicts === b.conflicts
    }

    function visit(target: var) {
        if (!samePlace(history[position], target)) {
            history = history.slice(0, position + 1).concat([target])
            position = history.length - 1
        }
        showPlace()
    }

    function showPlace() {
        if (startupError.length > 0) {
            onForm = false
            load(errorPage)
            return
        }
        const here = history[position]
        select(here)
        onForm = false
        load(here.conflicts ? conflictsPage : here.tenancyId ? tenancyPage : here.apartmentId ? apartmentPage
             : here.statementId ? statementPage : here.houseId ? housePage : housesPage)
    }

    function goBack() {
        if (!onForm)
            --position
        showPlace()
    }

    function goForward() {
        ++position
        showPlace()
    }

    // Nimmt Gelöschtes aus dem Verlauf. Wer gerade dort war, landet eine Ebene höher.
    function forget(id: string) {
        const here = history[position]
        const kept = []
        let newPosition = 0
        history.forEach((place, index) => {
            const last = kept[kept.length - 1]
            const gone = Object.values(place).includes(id)
            if (!gone && !(last && samePlace(last, place)))
                kept.push(place)
            if (index === position)
                newPosition = Math.max(0, kept.length - 1)
        })
        history = kept
        position = newPosition
        if (here.houseId === id)
            visit(at())
        else if (here.apartmentId === id)
            visit(at(here.houseId))
        else if (here.tenancyId === id)
            visit(at(here.houseId, here.apartmentId))
        else if (here.statementId === id)
            visit(at(here.houseId, here.apartmentId, here.tenancyId))
        else
            showPlace()
    }

    function select(target: var) {
        letters.reset()
        houses.load()
        conflicts.load()
        inConflicts = target.conflicts
        if (target.houseId) {
            apartments.load(target.houseId)
            statements.load(target.houseId)
        }
        if (target.apartmentId)
            tenancies.load(target.apartmentId)
        house = target.houseId ? houses.values(target.houseId) : ({})
        apartment = target.apartmentId ? apartments.values(target.apartmentId) : ({})
        tenancy = target.tenancyId ? tenancies.values(target.tenancyId) : ({})
        years = target.houseId ? statements.years(target.tenancyId) : []

        // Ein Mieter zeigt sein neuestes Jahr, wenn keins gewählt ist oder das gewählte
        // nach einer Änderung von Ein- oder Auszug nicht mehr zu ihm gehört.
        const known = years.some(entry => entry.id === target.statementId)
        statementId = known ? target.statementId
                            : target.tenancyId && years.length > 0 ? years[0].id : ""
        if (statementId)
            billing.load(statementId)

        if (target.houseId)
            navigation.expand(target.houseId)
        else
            navigation.load()
    }

    function load(component: Component) {
        page.sourceComponent = null // sonst bliebe ein offenes Formular gleicher Art stehen
        page.sourceComponent = component
    }

    // Verlässt den Bildschirm und fragt nach, falls Eingaben verloren gingen.
    function leave(action: var) {
        if ((page.item as FormPage)?.dirty ?? false)
            confirm.ask("Eingaben verwerfen?", "Ihre Eingaben wurden noch nicht gespeichert.",
                        "Weiter bearbeiten", "Verwerfen", action)
        else
            action.call()
    }

    property bool closeConfirmed: false

    onClosing: close => {
        if (closeConfirmed || startupError.length > 0)
            return
        close.accepted = false
        leave(() => Qt.callLater(finishClosing)) // erst eine Rückfrage zu Ende bringen
    }

    function finishClosing() {
        const quit = () => {
            closeConfirmed = true
            Qt.callLater(window.close)
        }
        const problem = backups.closingProblem()
        if (problem.length === 0)
            quit()
        else
            confirm.ask("Ohne Kopie beenden?", problem, "Zurück", "Trotzdem beenden", quit)
    }

    // --- Anlegen, Bearbeiten, Löschen ---

    function openForm(form: Component, id: string, title: string) {
        editId = id
        formTitle = title
        onForm = true
        load(form)
    }

    function showData() {
        if (startupError.length === 0)
            select(at())
        openForm(dataPage, "", "Daten")
    }

    function restore(path: string) {
        const text = backups.restoreText(path)
        if (text.length === 0)
            return
        confirm.ask("Daten ersetzen?", text, "Nein, abbrechen", "Ja, ersetzen", () => {
            if (!backups.restore(path))
                return
            // Nichts Gemerktes passt noch zu den neuen Daten.
            startupError = ""
            history = [at()]
            position = 0
            select(at())
        })
    }

    function editLandlord() {
        select(at())
        openForm(landlordForm, "1", "Vermieter")
    }

    function newHouse() {
        select(at())
        openForm(houseForm, "", "Haus anlegen")
    }

    function editHouse(id: string) {
        select(at(id))
        openForm(houseForm, id, "Bearbeiten")
    }

    function removeHouse(id: string) {
        confirm.askRemove("Haus löschen?", houses.removeText(id), () => {
            if (houses.remove(id))
                forget(id)
        })
    }

    function newApartment(houseId: string) {
        select(at(houseId))
        openForm(apartmentForm, "", "Wohnung anlegen")
    }

    function editApartment(houseId: string, id: string) {
        select(at(houseId, id))
        openForm(apartmentForm, id, "Bearbeiten")
    }

    function removeApartment(id: string) {
        confirm.askRemove("Wohnung löschen?", apartments.removeText(id), () => {
            if (apartments.remove(id))
                forget(id)
        })
    }

    function newTenancy(houseId: string, apartmentId: string) {
        select(at(houseId, apartmentId))
        openForm(tenancyForm, "", "Mieter eintragen")
    }

    function editTenancy(houseId: string, apartmentId: string, id: string) {
        select(at(houseId, apartmentId, id))
        openForm(tenancyForm, id, "Bearbeiten")
    }

    function removeTenancy(id: string) {
        confirm.askRemove("Mieter löschen?", tenancies.removeText(id), () => {
            if (tenancies.remove(id))
                forget(id)
        })
    }

    function newStatement(houseId: string) {
        select(at(houseId))
        openForm(statementForm, "", "Abrechnung anlegen")
    }

    function editStatement(houseId: string, id: string) {
        select(at(houseId, "", "", id))
        openForm(statementForm, id, "Bearbeiten")
    }

    function removeStatement(id: string) {
        confirm.askRemove("Abrechnung löschen?", statements.removeText(id), () => {
            if (statements.remove(id))
                forget(id)
        })
    }

    // --- Rechtsklick ---

    function showMenu(entries: var, source: Item, point: point) {
        const guarded = entries.map(entry => ({ text: entry.text, run: () => leave(entry.run) }))
        contextMenu.show(guarded, layout, source.mapToItem(layout, point))
    }

    function showPlaceMenu(target: var, source: Item, point: point) {
        const { houseId, apartmentId, tenancyId, statementId } = target
        const open = { text: "Öffnen", run: () => visit(target) }
        showMenu(tenancyId ? [
            open,
            { text: "Bearbeiten", run: () => editTenancy(houseId, apartmentId, tenancyId) },
            { text: "Löschen", run: () => removeTenancy(tenancyId) }
        ] : apartmentId ? [
            open,
            { text: "Bearbeiten", run: () => editApartment(houseId, apartmentId) },
            { text: "Mieter eintragen", run: () => newTenancy(houseId, apartmentId) },
            { text: "Löschen", run: () => removeApartment(apartmentId) }
        ] : statementId ? [
            open,
            { text: "Bearbeiten", run: () => editStatement(houseId, statementId) },
            { text: "Löschen", run: () => removeStatement(statementId) }
        ] : [
            open,
            { text: "Bearbeiten", run: () => editHouse(houseId) },
            { text: "Wohnung anlegen", run: () => newApartment(houseId) },
            { text: "Abrechnung anlegen", run: () => newStatement(houseId) },
            { text: "Löschen", run: () => removeHouse(houseId) }
        ], source, point)
    }

    width: 1200
    height: Math.min(800, Screen.desktopAvailableHeight - 60)
    minimumWidth: 1000
    minimumHeight: 560
    visible: true
    title: "Hausverwaltung"
    color: Theme.background

    Component.onCompleted: showPlace()

    Settings {
        id: settings
        location: window.settingsFile
        property bool dark: true
    }

    Binding {
        target: Theme
        property: "dark"
        value: settings.dark
    }

    Shortcut {
        sequence: "Alt+Left"
        enabled: menuBar.canGoBack && !confirm.visible
        onActivated: window.leave(window.goBack)
    }

    Shortcut {
        sequence: "Alt+Right"
        enabled: menuBar.canGoForward && !confirm.visible
        onActivated: window.goForward()
    }

    GridLayout {
        id: layout

        anchors.fill: parent
        columns: 2
        rowSpacing: 0
        columnSpacing: 0

        MenuBar {
            id: menuBar

            Layout.columnSpan: 2
            Layout.fillWidth: true
            canGoBack: window.onForm || window.position > 0
            canGoForward: !window.onForm && window.position < window.history.length - 1
            onBackRequested: window.leave(window.goBack)
            onForwardRequested: window.goForward()
            dataAttention: window.backups.reminder.length > 0
            conflictsEnabled: window.startupError.length === 0
            conflictCount: window.conflicts.openCount
            onConflictsRequested:
                window.leave(() => window.visit(window.atConflicts()))
            // Eine Diskette heißt für viele „Speichern“. Solange Eingaben offen sind, ist sie
            // deshalb gesperrt, sonst käme statt dessen die Frage, ob man sie verwerfen will.
            dataEnabled: !((page.item as FormPage)?.dirty ?? false)
            onDataRequested: window.leave(window.showData)
            landlordEnabled: window.startupError.length === 0
            onLandlordRequested: window.leave(window.editLandlord)
            onThemeToggled: settings.dark = !settings.dark
        }

        Sidebar {
            Layout.fillHeight: true
            visible: window.startupError.length === 0
            model: window.navigation
            currentHouseId: window.house.id ?? ""
            currentApartmentId: window.apartment.id ?? ""
            onOpened: (houseId, apartmentId) =>
                window.leave(() => window.visit(window.at(houseId, apartmentId)))
            onMenuRequested: (houseId, apartmentId, source, position) =>
                window.showPlaceMenu(window.at(houseId, apartmentId), source, position)
        }

        ColumnLayout {
            Layout.margins: Theme.margin
            Layout.topMargin: 24
            spacing: 20

            Breadcrumbs {
                visible: window.startupError.length === 0
                path: window.path
                onOpened: place => window.leave(() => window.visit(place))
                onMenuRequested: (place, source, position) =>
                    window.showPlaceMenu(place, source, position)
            }

            Loader {
                id: page

                Layout.fillWidth: true
                Layout.fillHeight: true
            }
        }
    }

    ConfirmDialog {
        id: confirm
    }

    ContextMenu {
        id: contextMenu
    }

    Component {
        id: housesPage

        ListPage {
            model: window.houses
            symbol: "houses"
            title: "Alle Häuser"
            subtitle: window.houses.summary
            editable: false
            listTitle: "Häuser"
            newText: "Haus anlegen"
            emptyText: "Es ist noch kein Haus angelegt. Klicken Sie rechts auf das Plus, um zu beginnen."
            onOpened: itemId => window.visit(window.at(itemId))
            onMenuRequested: (itemId, source, position) =>
                window.showPlaceMenu(window.at(itemId), source, position)
            onNewRequested: window.newHouse()
            sectionsVisible: window.backups.reminder.length > 0

            ColumnLayout {
                objectName: "backupReminder"
                Layout.fillWidth: true
                spacing: 16

                ErrorNote {
                    Layout.fillWidth: true
                    message: window.backups.reminder
                }

                RowLayout {
                    spacing: Theme.spacing

                    AppButton {
                        objectName: "reminderButton"
                        text: "Datensicherung öffnen"
                        onClicked: window.showData()
                    }

                    AppButton {
                        objectName: "laterButton"
                        text: "Morgen erinnern"
                        onClicked: window.backups.remindLater()
                    }
                }
            }
        }
    }

    Component {
        id: housePage

        ListPage {
            model: window.apartments
            symbol: "house"
            title: window.house.name ?? ""
            subtitle: window.house.address ?? ""
            parentTitle: "Alle Häuser"
            listTitle: "Wohnungen"
            newText: "Wohnung anlegen"
            emptyText: "In diesem Haus ist noch keine Wohnung angelegt."
            onOpened: itemId => window.visit(window.at(window.house.id, itemId))
            onMenuRequested: (itemId, source, position) =>
                window.showPlaceMenu(window.at(window.house.id, itemId), source, position)
            onNewRequested: window.newApartment(window.house.id)
            onUpRequested: window.visit(window.at())
            onEditRequested: window.editHouse(window.house.id)
            onRemoveRequested: window.removeHouse(window.house.id)

            SectionHeader {
                objectName: "statementSection"
                Layout.fillWidth: true
                title: "Abrechnungen"
                actionText: "Abrechnung anlegen"
                onActionRequested: window.newStatement(window.house.id)
            }

            ErrorNote {
                Layout.fillWidth: true
                message: window.statements.errorMessage
            }

            Text {
                Layout.fillWidth: true
                visible: window.years.length === 0
                text: "Für dieses Haus gibt es noch keine Abrechnung."
                color: Theme.textMuted
                font.pixelSize: Theme.fontNormal
                wrapMode: Text.WordWrap
            }

            YearBar {
                Layout.fillWidth: true
                years: window.years
                onOpened: id => window.visit(window.at(window.house.id, "", "", id))
                onMenuRequested: (id, source, position) =>
                    window.showPlaceMenu(window.at(window.house.id, "", "", id), source, position)
            }
        }
    }

    Component {
        id: statementPage

        ListPage {
            model: window.billing
            symbol: "bill"
            title: "Abrechnung " + window.year
            subtitle: window.billing.summary
            parentTitle: window.house.name ?? ""
            listTitle: "Mieter"
            emptyText: "In diesem Jahr ist in diesem Haus kein Mieter eingetragen."
            onOpened: itemId => window.visit(window.at(window.house.id,
                                                       window.billing.apartmentOf(itemId),
                                                       itemId, window.statementId))
            onMenuRequested: (itemId, source, position) =>
                window.showPlaceMenu(window.at(window.house.id, window.billing.apartmentOf(itemId),
                                               itemId, window.statementId), source, position)
            onUpRequested: window.visit(window.at(window.house.id))
            onEditRequested: window.editStatement(window.house.id, window.statementId)
            onRemoveRequested: window.removeStatement(window.statementId)
        }
    }

    Component {
        id: apartmentPage

        ListPage {
            readonly property string area: window.apartment.area ?? ""

            model: window.tenancies
            symbol: "door"
            parentTitle: window.house.name ?? ""
            title: window.apartment.name ?? ""
            subtitle: area.length > 0 ? "Wohnfläche: " + area + " m²" : "Wohnfläche fehlt"
            listTitle: "Mieter"
            newText: "Mieter eintragen"
            emptyText: "Für diese Wohnung ist noch kein Mieter eingetragen."
            onOpened: itemId =>
                window.visit(window.at(window.house.id, window.apartment.id, itemId))
            onMenuRequested: (itemId, source, position) =>
                window.showPlaceMenu(window.at(window.house.id, window.apartment.id, itemId),
                                     source, position)
            onNewRequested: window.newTenancy(window.house.id, window.apartment.id)
            onUpRequested: window.visit(window.at(window.house.id))
            onEditRequested: window.editApartment(window.house.id, window.apartment.id)
            onRemoveRequested: window.removeApartment(window.apartment.id)
        }
    }

    Component {
        id: tenancyPage

        TenancyPage {
            title: window.tenancy.tenant ?? ""
            subtitle: window.tenancy.summary ?? ""
            parentTitle: window.apartment.name ?? ""
            years: window.years
            statementId: window.statementId
            billing: window.statementId ? window.billing.ofTenancy(window.tenancy.id) : ({})
            onUpRequested: window.visit(window.at(window.house.id, window.apartment.id))
            onEditRequested: window.editTenancy(window.house.id, window.apartment.id,
                                                window.tenancy.id)
            onRemoveRequested: window.removeTenancy(window.tenancy.id)
            onYearOpened: id => window.visit(window.at(window.house.id, window.apartment.id,
                                                       window.tenancy.id, id))
            onYearMenuRequested: (id, source, position) =>
                window.showPlaceMenu(window.at(window.house.id, "", "", id), source, position)
            onStatementEditRequested: window.editStatement(window.house.id, window.statementId)
            savedPath: window.letters.savedPath
            errorMessage: window.letters.errorMessage
            onPdfRequested: {
                const file = window.letters.save(window.tenancy.id)
                if (file.toString().length > 0)
                    Qt.openUrlExternally(file)
            }
        }
    }

    Component {
        id: conflictsPage

        ConflictsPage {
            model: window.conflicts
            onUpRequested: window.visit(window.at())
            onOpened: conflict =>
                window.visit(window.at(conflict.houseId, conflict.apartmentId,
                                       conflict.tenancyId, conflict.statementId))
        }
    }

    // Nach dem Anlegen geht es dorthin, wo das Neue zu sehen ist, sonst zurück zum letzten Ort.

    Component {
        id: houseForm

        HouseForm {
            model: window.houses
            itemId: window.editId
            onSaved: savedId => itemId ? window.showPlace() : window.visit(window.at(savedId))
            onCancelled: window.showPlace()
        }
    }

    Component {
        id: apartmentForm

        ApartmentForm {
            model: window.apartments
            itemId: window.editId
            onSaved: itemId ? window.showPlace() : window.visit(window.at(window.house.id))
            onCancelled: window.showPlace()
        }
    }

    Component {
        id: tenancyForm

        TenancyForm {
            model: window.tenancies
            itemId: window.editId
            onSaved: itemId ? window.showPlace()
                            : window.visit(window.at(window.house.id, window.apartment.id))
            onCancelled: window.showPlace()
        }
    }

    Component {
        id: statementForm

        StatementForm {
            model: window.statements
            itemId: window.editId
            onSaved: savedId => itemId ? window.showPlace()
                                       : window.visit(window.at(window.house.id, "", "", savedId))
            onCancelled: window.showPlace()
        }
    }

    Component {
        id: landlordForm

        LandlordForm {
            model: window.landlord
            itemId: window.editId
            onSaved: window.showPlace()
            onCancelled: window.showPlace()
        }
    }

    Component {
        id: dataPage

        DataPage {
            model: window.backups
            onRestoreRequested: path => window.restore(path)
        }
    }

    Component {
        id: errorPage

        Text {
            text: "Die Daten können nicht geöffnet werden.\n\n" + window.startupError
                  + "\n\nEine frühere Sicherung lässt sich oben rechts unter „Daten sichern und "
                  + "übertragen“ zurückholen."
            color: Theme.text
            font.pixelSize: Theme.fontLarge
            wrapMode: Text.WordWrap
        }
    }
}
