# Hausverwaltung

Programm für private Vermieter, gebaut mit C++20, Qt 6.10 (QML) und SQLite.

## Bauen, starten, testen

```bash
cmake --preset debug
cmake --build --preset debug
./build/debug/src/app/hausverwaltung
ctest --preset debug
```

Mit `--data-dir <Ordner>` startet das Programm mit eigenen Testdaten, ohne die echten Daten anzufassen. Auch Sicherungen und PDFs landen dann in diesem Ordner.

## Aufbau

| Ordner | Inhalt |
|---|---|
| `src/core` | Datenbank und Rechenlogik, ohne Oberfläche |
| `src/app` | Programmstart und Verbindung zur Oberfläche |
| `src/app/qml` | Oberfläche; Farben und Maße in `Theme.qml` |
| `third_party` | Fremder Code: QR-Code-Generator von Project Nayuki (MIT-Lizenz) |
| `tests` | Automatische Tests |
| `installer` | Vorlage für den Windows-Installer |

## Windows-Installer

GitHub Actions baut ihn bei jedem Push. Danach prüft derselbe Lauf, ob ein Update aus dem laufenden Programm heraus klappt. Der Installer liegt beim jeweiligen Lauf unter „Artifacts“, zusammen mit Bildern der Oberfläche unter Windows.

## Neue Version veröffentlichen

1. Versionsnummer in `CMakeLists.txt` erhöhen, committen und pushen. Vorher in `CHANGELOG.md` kurz aufschreiben, was für den Auftraggeber neu ist (höchstens zehn Punkte, je eine Zeile). Steigt X oder Y in `X.Y.Z`, bekommt die Version einen neuen Eintrag. Steigt nur Z, den obersten Eintrag umbenennen (aus `1.2.0` wird `1.2.1`) und Neues oben ergänzen. Fehlt der Eintrag zur Version, schlagen die Tests fehl.
2. Den Installer aus diesem Lauf unter Windows ausprobieren.
3. Tag mit derselben Nummer pushen: `git tag v1.2.2 && git push origin v1.2.2`

Der Tag baut nichts neu: Er veröffentlicht genau den Installer aus dem Lauf zu diesem Commit. Gibt es dazu keinen erfolgreichen Lauf oder passt die Nummer nicht, bricht er ab. Die Punkte aus `CHANGELOG.md` stehen dann im Release und im Programm unter „Version und Updates“. GitHub hebt Installer 90 Tage auf. Ab dann findet das Programm die Version über „Nach Updates suchen“ und kann sie ab 1.2.0 selbst installieren.
