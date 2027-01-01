import QtQuick

// Alle Texte hinter dem „i“ in der oberen Leiste, je Seite ein Eintrag. Welcher gilt, steht in
// Main.helpTopic.
//   title    Überschrift
//   about    worum es auf der Seite geht, ein oder zwei Sätze
//   actions  was man hier tun kann, höchstens vier; darf leer sein
//   symbols  Symbole dieser Seite, die nicht jeder kennt; die Namen stehen in Icon.qml
// Was man zum Weiterkommen unbedingt wissen muss, gehört auf die Seite selbst und nicht hierher.
QtObject {
    readonly property var topics: ({
        houses: {
            title: "Alle Häuser",
            about: "Die Übersicht über Ihre Häuser. In der linken Leiste stehen sie ebenfalls, "
                   + "dort lassen sich auch die Wohnungen aufklappen. Die Jahreseinnahmen, "
                   + "oben und bei jedem Haus, sind Miete und Garage aller heutigen Mieter, auf zwölf "
                   + "Monate gerechnet.",
            actions: ["Haus anklicken: Wohnungen, Einnahmen, Wasserstände und Abrechnungen",
                      "Links an der Nummer ziehen: Reihenfolge ändern",
                      "Rechtsklick auf ein Haus: alle Möglichkeiten"],
            symbols: [{ symbol: "plus", text: "Haus anlegen" },
                      { symbol: "swords", text: "Konflikte: Werte, die nicht zusammenpassen" },
                      { symbol: "letter", text: "Ihre Anschrift, Ihr Konto und das Aussehen des Briefs" },
                      { symbol: "disk", text: "Daten sichern und übertragen" },
                      { symbol: "update", text: "Version des Programms, nach Updates suchen" },
                      { symbol: "zoomIn",
                        text: "Alles größer oder kleiner. Geht auch mit Strg und dem Mausrad" }]
        },

        // --- Haus ---

        apartments: {
            title: "Wohnungen",
            about: "Die Wohnungen dieses Hauses und wer dort wohnt. Die vier Knöpfe darüber "
                   + "wechseln zu Einnahmen, Wasserständen und Abrechnungen.",
            actions: ["Wohnung anklicken: ihre Mieter",
                      "Links an der Nummer ziehen: Reihenfolge ändern",
                      "Rechtsklick auf eine Wohnung: alle Möglichkeiten"],
            symbols: [{ symbol: "plus", text: "Wohnung anlegen" },
                      { symbol: "edit", text: "Name und Anschrift des Hauses ändern" },
                      { symbol: "up", text: "Zurück zu allen Häusern" }]
        },
        income: {
            title: "Einnahmen",
            about: "Was die Mieter im gewählten Monat zahlen, darunter die Summen für den Monat "
                   + "und das ganze Jahr. Hier wird nichts eingegeben.",
            actions: ["Pfeile neben dem Monat: anderer Monat",
                      "Zeile anklicken: zum Mieter. Dort ändern Sie die Beträge über den Stift "
                      + "neben dem Namen"],
            symbols: [{ symbol: "printer", text: "Liste als PDF zum Drucken erstellen" }]
        },
        waterYears: {
            title: "Wasserstände",
            about: "Für jedes Jahr eine Liste mit den Ständen aller Wasserzähler im Haus.",
            actions: ["Jahr anklicken: Verbrauch je Mieter",
                      "Neues Jahr anlegen: Zähler und alte Stände werden übernommen"],
            symbols: [{ symbol: "plus", text: "Wasserstände für ein Jahr anlegen" }]
        },
        statementYears: {
            title: "Abrechnungen",
            about: "Für jedes Jahr eine Abrechnung für das ganze Haus. Daraus berechnet das "
                   + "Programm den Anteil jedes Mieters.",
            actions: ["Jahr anklicken: Ergebnis je Mieter",
                      "Neues Jahr anlegen: Die Posten werden aus der letzten Abrechnung übernommen"],
            symbols: [{ symbol: "plus", text: "Abrechnung für ein Jahr anlegen" }]
        },
        water: {
            title: "Wasserstände eines Jahres",
            about: "Was jeder Mieter in diesem Jahr verbraucht hat. Der Verbrauch kommt von hier "
                   + "in die Abrechnung, wenn dort nach m³ verteilt wird. Ganz oben steht, wie "
                   + "viel vom Wasser der Hauptwasseruhr den Mietern zugeordnet ist.",
            actions: ["Zum Ablesen ausdrucken: Fehlende Stände bleiben im PDF frei und lassen sich "
                      + "von Hand eintragen"],
            symbols: [{ symbol: "printer", text: "Liste als PDF zum Drucken erstellen" },
                      { symbol: "edit", text: "Stände eintragen oder ändern" }]
        },
        statement: {
            title: "Abrechnung eines Jahres",
            about: "Das Ergebnis für jeden Mieter: Nachzahlung oder Guthaben. Steht dort "
                   + "„unvollständig“, fehlt noch eine Angabe.",
            actions: ["Mieter anklicken: seine Abrechnung und der Brief als PDF"],
            symbols: [{ symbol: "edit", text: "Kosten und Angaben je Mieter ändern" }]
        },

        // --- Wohnung und Mieter ---

        apartment: {
            title: "Wohnung",
            about: "Alle Mieter dieser Wohnung, auch frühere. LEERSTAND steht für die Zeit "
                   + "dazwischen und ergibt sich aus Auszug und Einzug.",
            actions: ["Mieter anklicken: seine Abrechnungen",
                      "Mieterwechsel: beim bisherigen Mieter den Auszug eintragen, dann den neuen "
                      + "über das Plus anlegen"],
            symbols: [{ symbol: "plus", text: "Mieter eintragen" },
                      { symbol: "edit", text: "Bezeichnung und Wohnfläche ändern" },
                      { symbol: "up", text: "Zurück zum Haus" }]
        },
        tenant: {
            title: "Mieter",
            about: "Die Abrechnung dieses Mieters für ein Jahr, berechnet aus den Kosten des Hauses.",
            actions: ["Jahr anklicken: Abrechnung eines anderen Jahres",
                      "Stift neben dem Namen: Einzug, Auszug, Personen und Monatsbeträge",
                      "Stift neben „Abrechnung“: Kosten und Angaben des Jahres"],
            symbols: [{ symbol: "printer",
                        text: "Brief als PDF erstellen. Erscheint, sobald die Abrechnung vollständig ist" }]
        },

        // --- Übergreifend ---

        conflicts: {
            title: "Konflikte",
            about: "Werte, die nicht zusammenpassen, zum Beispiel eine Vorauszahlung, die von den "
                   + "vereinbarten Monatsbeträgen abweicht. Die Zahl am Symbol oben zählt die offenen.",
            actions: ["Wert falsch: Seite öffnen und dort ändern. Der Konflikt verschwindet von selbst",
                      "Wert richtig: „Als geklärt markieren“"],
            symbols: []
        },
        landlord: {
            title: "Vermieter und Brief",
            about: "Ihre Anschrift, Ihr Konto und das Aussehen des Briefs. Das gilt für alle Häuser "
                   + "und jeden Brief, den Sie ab jetzt erstellen.",
            actions: ["„Muster ansehen“: zeigt den Brief mit Beispielzahlen"],
            symbols: []
        },
        data: {
            title: "Daten sichern",
            about: "Hier sorgen Sie dafür, dass nichts verloren geht, auch wenn der Computer "
                   + "kaputtgeht.",
            actions: ["Zweiten Ort wählen: Danach kopiert das Programm jede Sicherung von selbst dorthin",
                      "Neuer Computer: hier alles exportieren und dort importieren",
                      "Etwas versehentlich gelöscht: unten eine frühere Sicherung zurückholen"],
            symbols: []
        },

        // --- Formulare ---

        houseForm: {
            title: "Haus eintragen",
            about: "Name und Anschrift des Hauses. Die Anschrift steht später im Brief an die "
                   + "Mieter. Die Nummer bestimmt nur die Reihenfolge in der Liste, sie ist nicht "
                   + "die Hausnummer.",
            actions: [],
            symbols: []
        },
        apartmentForm: {
            title: "Wohnung eintragen",
            about: "Die Wohnfläche wird für alle Kosten gebraucht, die nach m² verteilt werden. "
                   + "Die Nummer bestimmt die Reihenfolge in allen Listen dieses Hauses.",
            actions: [],
            symbols: []
        },
        tenancyForm: {
            title: "Mieter eintragen",
            about: "Einzug, Auszug und Personenzahl bestimmen den Anteil an den Kosten. Aus den "
                   + "monatlichen Zahlungen entstehen die Einnahmen und die Vorauszahlungen.",
            actions: ["Mieterhöhung: über das Plus bei „Monatliche Zahlungen“ eintragen und die "
                      + "alten Beträge stehen lassen",
                      "Andere Personenzahl: ebenso über das Plus, mit dem Datum der Änderung",
                      "Firma: bei der Anrede „Damen und Herren“ wählen"],
            symbols: [{ symbol: "plus", text: "Änderung ab einem bestimmten Zeitpunkt eintragen" }]
        },
        statementForm: {
            title: "Abrechnung eintragen",
            about: "Oben die Kosten des ganzen Hauses, unten die Angaben zu jedem Mieter. Fehlt noch "
                   + "eine Rechnung, können Sie trotzdem speichern und sie später ergänzen.",
            actions: ["Eingabetaste: zum nächsten Feld, nach dem letzten wird gespeichert",
                      "Vorauszahlung leeren: Es gelten wieder die vereinbarten Monatsbeträge",
                      "LEERSTAND: die Heizkosten des Messdienstes für die leere Wohnung. Unter "
                      + "„Angaben je Mieter“ steht, ob alle Heizkosten zugeordnet sind",
                      "KEIN MIETER EINGETRAGEN: Wohnte hier vorher jemand, diesen Mieter bei der "
                      + "Wohnung anlegen. Sonst angeben, dass sie leer war"],
            symbols: [{ symbol: "plus", text: "Weiteren Posten hinzufügen" }]
        },
        waterForm: {
            title: "Wasserstände eintragen",
            about: "Für jeden Zähler den Stand am Jahresende, nach einem Auszug den Stand an diesem "
                   + "Tag. Fehlt noch einer, können Sie trotzdem speichern.",
            actions: ["Hauptwasseruhr: Unter „Stände je Mieter“ steht, wie viel von ihrem Wasser "
                      + "den Mietern schon zugeordnet ist",
                      "Eingabetaste: zum nächsten neuen Stand",
                      "Alten Stand leeren: Es gilt wieder der zuletzt abgelesene"],
            symbols: [{ symbol: "plus", text: "Zähler hinzufügen, zum Beispiel nach einem Tausch" }]
        }
    })
}
