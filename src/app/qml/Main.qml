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
    required property var water
    required property var incomes
    required property var conflicts
    required property var landlord
    required property var letters
    required property var backups
    required property var navigation
    required property var updates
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
    property string view // Ansicht des Hauses, siehe atView()
    property string incomeMonth // „JJJJ-MM“, leer = der laufende
    property var years: [] // Abrechnungen des Hauses oder des Mieters
    property string statementId // geöffnete Abrechnung
    property var waterYears: [] // Wasserstände des Hauses
    property string sheetId // geöffnete Wasserstände
    readonly property string waterYear: waterYears.find(entry => entry.id === sheetId)?.text ?? ""
    readonly property string year: years.find(entry => entry.id === statementId)?.text ?? ""

    // Offenes Formular. editId ist leer, wenn etwas neu angelegt wird.
    property bool onForm: false
    property string formTitle
    property string editId

    readonly property var viewNames: ({ income: "Einnahmen", water: "Wasserstände",
                                        statements: "Abrechnungen" })

    readonly property var path: {
        const result = [{ text: "Alle Häuser", place: at() }]
        if (house.id)
            result.push({ text: house.name, place: at(house.id) })
        if (apartment.id)
            result.push({ text: apartment.name, place: at(house.id, apartment.id) })
        if (tenancy.id)
            result.push({ text: tenancy.tenant, place: at(house.id, apartment.id, tenancy.id) })
        // Ein Jahr liegt unter der Ansicht, in der es aufgelistet ist.
        const inYear = !tenancy.id && year.length > 0
        const shown = inYear ? "statements" : waterYear.length > 0 ? "water" : view
        if (shown.length > 0)
            result.push({ text: viewNames[shown], place: atView(house.id, shown) })
        if (inYear)
            result.push({ text: year, place: at(house.id, "", "", statementId) })
        if (waterYear.length > 0)
            result.push({ text: waterYear, place: atWater(house.id, sheetId) })
        if (inConflicts)
            result.push({ text: "Konflikte", place: atConflicts() })
        if (onForm)
            result.push({ text: formTitle })
        return result
    }

    // Welche Erklärung hinter dem „i“ steht, siehe HelpTexts.
    readonly property string helpTopic: {
        switch (page.sourceComponent) {
        case housesPage: return "houses"
        case housePage: return view === "income" ? "income" : view === "water" ? "waterYears"
                               : view === "statements" ? "statementYears" : "apartments"
        case apartmentPage: return "apartment"
        case tenancyPage: return "tenant"
        case waterPage: return "water"
        case statementPage: return "statement"
        case conflictsPage: return "conflicts"
        case landlordForm: return "landlord"
        case dataPage: return "data"
        case houseForm: return "houseForm"
        case apartmentForm: return "apartmentForm"
        case tenancyForm: return "tenancyForm"
        case statementForm: return "statementForm"
        case waterForm: return "waterForm"
        }
        return ""
    }

    // --- Orte ---

    // Ein Ort: die Übersicht (alles leer), ein Haus, eine Wohnung, ein Mieter oder die
    // Abrechnung eines Hauses. Bei einem Mieter wählt statementId das Jahr; leer = das neueste.
    function at(houseId = "", apartmentId = "", tenancyId = "", statementId = ""): var {
        return { houseId, apartmentId, tenancyId, statementId, sheetId: "", view: "",
                 conflicts: false }
    }

    // Eine Ansicht des Hauses: "income", "water" oder "statements"; leer sind die Wohnungen.
    // Welcher Monat bei den Einnahmen zu sehen ist, steht in incomeMonth.
    function atView(houseId: string, view: string): var {
        return Object.assign(at(houseId), { view })
    }

    function showView(houseId: string, view: string) {
        incomeMonth = ""
        visit(atView(houseId, view))
    }

    // Die Wasserstände eines Hauses für ein Jahr.
    function atWater(houseId: string, sheetId: string): var {
        return Object.assign(at(houseId), { sheetId })
    }

    // Die Liste der Konflikte gehört zu keinem Haus.
    function atConflicts(): var {
        return Object.assign(at(), { conflicts: true })
    }

    function samePlace(a: var, b: var): bool {
        return a.houseId === b.houseId && a.apartmentId === b.apartmentId
                && a.tenancyId === b.tenancyId && a.statementId === b.statementId
                && a.sheetId === b.sheetId && a.view === b.view && a.conflicts === b.conflicts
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
        const sameHouse = !onForm && house.id === here.houseId
        select(here)
        onForm = false
        const next = here.conflicts ? conflictsPage : here.sheetId ? waterPage : here.tenancyId ? tenancyPage
                : here.apartmentId ? apartmentPage : here.statementId ? statementPage
                : here.houseId ? housePage : housesPage
        // Beim Wechsel der Ansicht bleiben Kopf und Knöpfe stehen.
        if (!(sameHouse && next === housePage && page.sourceComponent === housePage))
            load(next)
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
            visit(here.tenancyId ? at(here.houseId, here.apartmentId, here.tenancyId)
                                 : atView(here.houseId, "statements"))
        else if (here.sheetId === id)
            visit(atView(here.houseId, "water"))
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
            statements.load(target.houseId, target.view === "statements")
            water.load(target.houseId, target.view === "water")
        }
        if (target.apartmentId)
            tenancies.load(target.apartmentId)
        house = target.houseId ? houses.values(target.houseId) : ({})
        apartment = target.apartmentId ? apartments.values(target.apartmentId) : ({})
        tenancy = target.tenancyId ? tenancies.values(target.tenancyId) : ({})
        waterYears = target.houseId ? water.years() : []
        sheetId = target.sheetId
        view = target.view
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

    // Fragt wie beim Beenden nach, sichert, startet das Installationsprogramm und beendet das
    // Programm. Geht auch, wenn sich die Daten nicht öffnen lassen: Vielleicht hilft gerade das.
    function installUpdate() {
        if (startupError.length > 0)
            quitForUpdate()
        else
            leave(() => Qt.callLater(finishClosing, true))
    }

    function quitForUpdate() {
        if (updates.install()) {
            closeConfirmed = true
            Qt.callLater(window.close)
        }
    }

    Connections {
        target: window.updates
        function onFetched() { window.installUpdate() }
    }

    function finishClosing(forUpdate = false) {
        const quit = () => {
            if (forUpdate) {
                quitForUpdate()
                return
            }
            closeConfirmed = true
            Qt.callLater(window.close)
        }
        const problem = backups.closingProblem()
        if (problem.length === 0)
            quit()
        else
            confirm.ask("Ohne Kopie beenden?", problem, "Zurück",
                        forUpdate ? "Trotzdem aktualisieren" : "Trotzdem beenden", quit)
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

    // Seitenleiste und Konflikte folgen der Reihenfolge der Häuser und Wohnungen.
    function showOrder() {
        navigation.load()
        conflicts.load()
    }

    function renumber(model: var, title: string, what: string) {
        confirm.ask(title, what + " bekommen die Nummern 1 bis " + model.count
                    + ", von oben nach unten in der jetzigen Reihenfolge. "
                    + "Die bisherigen Nummern gehen verloren.",
                    "Abbrechen", "Neu nummerieren", () => {
            if (model.renumber())
                showOrder()
        })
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
        select(atView(houseId, "statements"))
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

    function newWater(houseId: string) {
        select(atView(houseId, "water"))
        openForm(waterForm, "", "Wasserstände anlegen")
    }

    function editWater(houseId: string, id: string) {
        select(atWater(houseId, id))
        openForm(waterForm, id, "Bearbeiten")
    }

    function removeWater(id: string) {
        confirm.askRemove("Wasserstände löschen?", water.removeText(id), () => {
            if (water.remove(id))
                forget(id)
        })
    }

    // --- Rechtsklick ---

    function showMenu(entries: var, source: Item, point: point) {
        const guarded = entries.map(entry => ({ text: entry.text, run: () => leave(entry.run) }))
        contextMenu.show(guarded, layout, source.mapToItem(layout, point))
    }

    function showPlaceMenu(target: var, source: Item, point: point) {
        const { houseId, apartmentId, tenancyId, statementId, sheetId, view } = target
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
        ] : view === "income" ? [open] : view === "water" ? [
            open,
            { text: "Wasserstände anlegen", run: () => newWater(houseId) }
        ] : view === "statements" ? [
            open,
            { text: "Abrechnung anlegen", run: () => newStatement(houseId) }
        ] : sheetId ? [
            open,
            { text: "Bearbeiten", run: () => editWater(houseId, sheetId) },
            { text: "Löschen", run: () => removeWater(sheetId) }
        ] : [
            open,
            { text: "Bearbeiten", run: () => editHouse(houseId) },
            { text: "Wohnung anlegen", run: () => newApartment(houseId) },
            { text: "Abrechnung anlegen", run: () => newStatement(houseId) },
            { text: "Wasserstände anlegen", run: () => newWater(houseId) },
            { text: "Einnahmen ansehen", run: () => showView(houseId, "income") },
            { text: "Löschen", run: () => removeHouse(houseId) }
        ], source, point)
    }

    // Zu Beginn füllt das Fenster den Bildschirm. Diese Größe gilt, sobald jemand es verkleinert.
    // Nur feste Zahlen: Hinge hier etwas vom Zoom ab, würde er das Fenster verändern.
    width: 1200
    height: 640
    minimumWidth: 700
    minimumHeight: 400
    visibility: Window.Maximized
    title: "Hausverwaltung"
    color: Theme.background

    Component.onCompleted: showPlace()

    Settings {
        id: settings
        location: window.settingsFile
        property bool dark: true
        property int zoom: 0 // siehe Zoom.chosen
    }

    Binding {
        target: Theme
        property: "dark"
        value: settings.dark
    }

    Binding {
        target: Theme
        property: "pixels"
        value: zoom.factor * Screen.devicePixelRatio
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

    Shortcut {
        sequences: [StandardKey.ZoomIn, "Ctrl+="]
        onActivated: zoom.grow()
    }

    Shortcut {
        sequences: [StandardKey.ZoomOut]
        onActivated: zoom.shrink()
    }

    Shortcut {
        sequence: "Ctrl+0"
        onActivated: zoom.reset()
    }

    Zoom {
        id: zoom

        window: window
        screenSize: Qt.size(Screen.width, Screen.height)
        minimumSize: Qt.size(1000, 560)
        chosen: settings.zoom
        onRequested: percent => settings.zoom = percent
    }

    GridLayout {
        id: layout

        parent: zoom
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
            helpTopic: window.helpTopic
            updates: window.updates
            onInstallRequested: window.installUpdate()
            zoomPercent: zoom.percent
            canZoomIn: zoom.canGrow
            canZoomOut: zoom.canShrink
            onZoomInRequested: zoom.grow()
            onZoomOutRequested: zoom.shrink()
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
            amount: window.houses.yearlyIncome
            amountText: "Jahreseinnahmen" + (window.houses.yearlyComplete ? "" : " (unvollständig)")
            editable: false
            listTitle: "Häuser"
            newText: "Haus anlegen"
            emptyText: "Es ist noch kein Haus angelegt. Klicken Sie rechts auf das Plus, um zu beginnen."
            onOpened: itemId => window.visit(window.at(itemId))
            onMenuRequested: (itemId, source, position) =>
                window.showPlaceMenu(window.at(itemId), source, position)
            onNewRequested: window.newHouse()
            sortable: true
            onReordered: window.showOrder()
            onRenumberRequested: window.renumber(window.houses, "Häuser neu nummerieren?", "Die Häuser")
            sectionsVisible: window.backups.reminder.length > 0

            ColumnLayout {
                objectName: "backupReminder"
                Layout.fillWidth: true
                spacing: 16

                ErrorNote {
                    Layout.fillWidth: true
                    message: window.backups.reminder
                }

                ButtonRow {
                    AppButton {
                        objectName: "reminderButton"
                        Layout.fillWidth: true
                        text: "Datensicherung öffnen"
                        onClicked: window.showData()
                    }

                    AppButton {
                        objectName: "laterButton"
                        Layout.fillWidth: true
                        text: "Morgen erinnern"
                        onClicked: window.backups.remindLater()
                    }
                }
            }
        }
    }

    Component {
        id: housePage

        HousePage {
            title: window.house.name ?? ""
            subtitle: window.house.address ?? ""
            view: window.view
            content: window.view === "income" ? incomeView : window.view === "water" ? waterView
                     : window.view === "statements" ? statementsView : apartmentsView
            onViewRequested: view => window.showView(window.house.id, view)
            onUpRequested: window.visit(window.at())
            onEditRequested: window.editHouse(window.house.id)
            onRemoveRequested: window.removeHouse(window.house.id)
        }
    }

    Component {
        id: apartmentsView

        ListContent {
            model: window.apartments
            listTitle: "Wohnungen"
            newText: "Wohnung anlegen"
            emptyText: "In diesem Haus ist noch keine Wohnung angelegt."
            onOpened: itemId => window.visit(window.at(window.house.id, itemId))
            onMenuRequested: (itemId, source, position) =>
                window.showPlaceMenu(window.at(window.house.id, itemId), source, position)
            onNewRequested: window.newApartment(window.house.id)
            sortable: true
            onReordered: window.showOrder()
            onRenumberRequested: window.renumber(window.apartments, "Wohnungen neu nummerieren?",
                                                 "Die Wohnungen dieses Hauses")
        }
    }

    Component {
        id: incomeView

        IncomeView {
            income: window.incomes.of(window.house.id, window.incomeMonth)
            savedPath: window.letters.savedPath
            errorMessage: window.letters.errorMessage
            onMonthRequested: month => {
                window.letters.reset()
                window.incomeMonth = month
            }
            onOpened: line =>
                window.visit(window.at(window.house.id, line.apartmentId, line.tenancyId))
            onMenuRequested: (line, source, position) =>
                window.showPlaceMenu(window.at(window.house.id, line.apartmentId, line.tenancyId),
                                     source, position)
            onPdfRequested: {
                const file = window.letters.saveIncome(window.house.id, window.incomeMonth)
                if (file.toString().length > 0)
                    Qt.openUrlExternally(file)
            }
        }
    }

    Component {
        id: waterView

        ListContent {
            model: window.water
            listTitle: "Wasserstände"
            newText: "Wasserstände anlegen"
            emptyText: "Für dieses Haus sind noch keine Wasserstände eingetragen."
            onOpened: itemId => window.visit(window.atWater(window.house.id, itemId))
            onMenuRequested: (itemId, source, position) =>
                window.showPlaceMenu(window.atWater(window.house.id, itemId), source, position)
            onNewRequested: window.newWater(window.house.id)
        }
    }

    Component {
        id: statementsView

        ListContent {
            model: window.statements
            listTitle: "Abrechnungen"
            newText: "Abrechnung anlegen"
            emptyText: "Für dieses Haus gibt es noch keine Abrechnung."
            onOpened: itemId => window.visit(window.at(window.house.id, "", "", itemId))
            onMenuRequested: (itemId, source, position) =>
                window.showPlaceMenu(window.at(window.house.id, "", "", itemId), source, position)
            onNewRequested: window.newStatement(window.house.id)
        }
    }

    Component {
        id: waterPage

        WaterPage {
            sheet: window.water.sheet(window.sheetId)
            title: "Wasserstände " + window.waterYear
            parentTitle: "Wasserstände"
            onUpRequested: window.visit(window.atView(window.house.id, "water"))
            onEditRequested: window.editWater(window.house.id, window.sheetId)
            onRemoveRequested: window.removeWater(window.sheetId)
            savedPath: window.letters.savedPath
            errorMessage: window.letters.errorMessage
            onPdfRequested: {
                const file = window.letters.saveWater(window.sheetId)
                if (file.toString().length > 0)
                    Qt.openUrlExternally(file)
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
            parentTitle: "Abrechnungen"
            listTitle: "Mieter"
            emptyText: "In diesem Jahr ist in diesem Haus kein Mieter eingetragen."
            onOpened: itemId => window.visit(window.at(window.house.id,
                                                       window.billing.apartmentOf(itemId),
                                                       itemId, window.statementId))
            onMenuRequested: (itemId, source, position) =>
                window.showPlaceMenu(window.at(window.house.id, window.billing.apartmentOf(itemId),
                                               itemId, window.statementId), source, position)
            onUpRequested: window.visit(window.atView(window.house.id, "statements"))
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
                window.visit(conflict.sheetId
                             ? window.atWater(conflict.houseId, conflict.sheetId)
                             : window.at(conflict.houseId, conflict.apartmentId,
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
        id: waterForm

        WaterForm {
            model: window.water
            itemId: window.editId
            onSaved: savedId => itemId ? window.showPlace()
                                       : window.visit(window.atWater(window.house.id, savedId))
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
                  + "\n\nEine frühere Sicherung lässt sich oben unter „Daten sichern und "
                  + "übertragen“ zurückholen."
            color: Theme.text
            font.pixelSize: Theme.fontLarge
            wrapMode: Text.WordWrap
        }
    }
}
