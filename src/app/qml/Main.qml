pragma ComponentBehavior: Bound
import QtCore
import QtQuick
import QtQuick.Layouts

Window {
    id: window

    required property var houses
    required property var apartments
    required property var tenancies
    required property var navigation
    required property string startupError
    required property url settingsFile

    property alias dark: settings.dark

    // Besuchte Orte für Zurück und Vorwärts. Ein Ort ist die Übersicht (beides leer),
    // ein Haus oder eine Wohnung. Formulare sind keine Orte, sie liegen über dem aktuellen.
    property var history: [{ houseId: "", apartmentId: "" }]
    property int position: 0

    // Worum es auf dem Bildschirm geht; bei einem Formular kann das ein anderer Ort sein.
    property var house: ({})
    property var apartment: ({})

    // Offenes Formular. editId ist leer, wenn etwas neu angelegt wird.
    property bool onForm: false
    property string formTitle
    property string editId

    readonly property var path: {
        const result = [{ text: "Alle Häuser", houseId: "", apartmentId: "" }]
        if (house.id)
            result.push({ text: house.name, houseId: house.id, apartmentId: "" })
        if (apartment.id)
            result.push({ text: apartment.name, houseId: house.id, apartmentId: apartment.id })
        if (onForm)
            result.push({ text: formTitle, houseId: "", apartmentId: "" })
        return result
    }

    // --- Orte ---

    function visit(houseId: string, apartmentId: string) {
        const here = history[position]
        if (here.houseId !== houseId || here.apartmentId !== apartmentId) {
            history = history.slice(0, position + 1)
                             .concat([{ houseId: houseId, apartmentId: apartmentId }])
            position = history.length - 1
        }
        showPlace()
    }

    function showPlace() {
        const place = history[position]
        select(place.houseId, place.apartmentId)
        onForm = false
        load(place.apartmentId ? apartmentPage : place.houseId ? housePage : housesPage)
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
            const gone = place.houseId === id || place.apartmentId === id
            const repeated = last && last.houseId === place.houseId
                                  && last.apartmentId === place.apartmentId
            if (!gone && !repeated)
                kept.push(place)
            if (index === position)
                newPosition = kept.length - 1
        })
        history = kept
        position = newPosition
        if (here.houseId === id)
            visit("", "")
        else if (here.apartmentId === id)
            visit(here.houseId, "")
        else
            showPlace()
    }

    function select(houseId: string, apartmentId: string) {
        houses.load()
        if (houseId)
            apartments.load(houseId)
        if (apartmentId)
            tenancies.load(apartmentId)
        house = houseId ? houses.values(houseId) : ({})
        apartment = apartmentId ? apartments.values(apartmentId) : ({})
        if (houseId)
            navigation.expand(houseId)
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

    // --- Anlegen, Bearbeiten, Löschen ---

    function openForm(form: Component, id: string, title: string) {
        editId = id
        formTitle = title
        onForm = true
        load(form)
    }

    function newHouse() {
        select("", "")
        openForm(houseForm, "", "Haus anlegen")
    }

    function editHouse(id: string) {
        select(id, "")
        openForm(houseForm, id, "Bearbeiten")
    }

    function removeHouse(id: string) {
        confirm.askRemove("Haus löschen?", houses.removeText(id), () => {
            if (houses.remove(id))
                forget(id)
        })
    }

    function newApartment(houseId: string) {
        select(houseId, "")
        openForm(apartmentForm, "", "Wohnung anlegen")
    }

    function editApartment(houseId: string, id: string) {
        select(houseId, id)
        openForm(apartmentForm, id, "Bearbeiten")
    }

    function removeApartment(id: string) {
        confirm.askRemove("Wohnung löschen?", apartments.removeText(id), () => {
            if (apartments.remove(id))
                forget(id)
        })
    }

    function newTenancy(houseId: string, apartmentId: string) {
        select(houseId, apartmentId)
        openForm(tenancyForm, "", "Mieter eintragen")
    }

    function editTenancy(id: string) {
        openForm(tenancyForm, id, "Mieter bearbeiten")
    }

    function removeTenancy(id: string) {
        confirm.askRemove("Mieter löschen?", tenancies.removeText(id), () => {
            if (tenancies.remove(id))
                showPlace()
        })
    }

    // --- Rechtsklick ---

    function showMenu(entries: var, source: Item, point: point) {
        const guarded = entries.map(entry => ({ text: entry.text, run: () => leave(entry.run) }))
        contextMenu.show(guarded, layout, source.mapToItem(layout, point))
    }

    function showPlaceMenu(houseId: string, apartmentId: string, source: Item, point: point) {
        showMenu(apartmentId ? [
            { text: "Öffnen", run: () => visit(houseId, apartmentId) },
            { text: "Bearbeiten", run: () => editApartment(houseId, apartmentId) },
            { text: "Mieter eintragen", run: () => newTenancy(houseId, apartmentId) },
            { text: "Löschen", run: () => removeApartment(apartmentId) }
        ] : [
            { text: "Öffnen", run: () => visit(houseId, "") },
            { text: "Bearbeiten", run: () => editHouse(houseId) },
            { text: "Wohnung anlegen", run: () => newApartment(houseId) },
            { text: "Löschen", run: () => removeHouse(houseId) }
        ], source, point)
    }

    function showTenancyMenu(id: string, source: Item, point: point) {
        showMenu([
            { text: "Bearbeiten", run: () => editTenancy(id) },
            { text: "Löschen", run: () => removeTenancy(id) }
        ], source, point)
    }

    width: 1200
    height: Math.min(800, Screen.desktopAvailableHeight - 60)
    minimumWidth: 1000
    minimumHeight: 560
    visible: true
    title: "Nebenkostenabrechnung"
    color: Theme.background

    Component.onCompleted: {
        if (startupError.length > 0)
            page.sourceComponent = errorPage
        else
            showPlace()
    }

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
            onThemeToggled: settings.dark = !settings.dark
        }

        Sidebar {
            Layout.fillHeight: true
            visible: window.startupError.length === 0
            model: window.navigation
            currentHouseId: window.house.id ?? ""
            currentApartmentId: window.apartment.id ?? ""
            onOpened: (houseId, apartmentId) =>
                window.leave(() => window.visit(houseId, apartmentId))
            onMenuRequested: (houseId, apartmentId, source, position) =>
                window.showPlaceMenu(houseId, apartmentId, source, position)
        }

        ColumnLayout {
            Layout.margins: Theme.margin
            Layout.topMargin: 24
            spacing: 20

            Breadcrumbs {
                visible: window.startupError.length === 0
                path: window.path
                onOpened: (houseId, apartmentId) =>
                    window.leave(() => window.visit(houseId, apartmentId))
                onMenuRequested: (houseId, apartmentId, source, position) =>
                    window.showPlaceMenu(houseId, apartmentId, source, position)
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
            onOpened: itemId => window.visit(itemId, "")
            onMenuRequested: (itemId, source, position) =>
                window.showPlaceMenu(itemId, "", source, position)
            onNewRequested: window.newHouse()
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
            onOpened: itemId => window.visit(window.house.id, itemId)
            onMenuRequested: (itemId, source, position) =>
                window.showPlaceMenu(window.house.id, itemId, source, position)
            onNewRequested: window.newApartment(window.house.id)
            onUpRequested: window.visit("", "")
            onEditRequested: window.editHouse(window.house.id)
            onRemoveRequested: window.removeHouse(window.house.id)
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
            onOpened: itemId => window.editTenancy(itemId)
            onMenuRequested: (itemId, source, position) =>
                window.showTenancyMenu(itemId, source, position)
            onNewRequested: window.newTenancy(window.house.id, window.apartment.id)
            onUpRequested: window.visit(window.house.id, "")
            onEditRequested: window.editApartment(window.house.id, window.apartment.id)
            onRemoveRequested: window.removeApartment(window.apartment.id)
        }
    }

    // Nach dem Anlegen geht es dorthin, wo das Neue zu sehen ist, sonst zurück zum letzten Ort.

    Component {
        id: houseForm

        HouseForm {
            model: window.houses
            itemId: window.editId
            onSaved: savedId => itemId ? window.showPlace() : window.visit(savedId, "")
            onCancelled: window.showPlace()
        }
    }

    Component {
        id: apartmentForm

        ApartmentForm {
            model: window.apartments
            itemId: window.editId
            onSaved: itemId ? window.showPlace() : window.visit(window.house.id, "")
            onCancelled: window.showPlace()
        }
    }

    Component {
        id: tenancyForm

        TenancyForm {
            model: window.tenancies
            itemId: window.editId
            onSaved: itemId ? window.showPlace()
                            : window.visit(window.house.id, window.apartment.id)
            onCancelled: window.showPlace()
            onRemoveRequested: window.removeTenancy(itemId)
        }
    }

    Component {
        id: errorPage

        Text {
            text: "Die Daten können nicht geöffnet werden.\n\n" + window.startupError
            color: Theme.text
            font.pixelSize: Theme.fontLarge
            wrapMode: Text.WordWrap
        }
    }
}
