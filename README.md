# Nebenkostenabrechnung

Programm für private Vermieter, gebaut mit C++20, Qt 6.10 (QML) und SQLite.

## Bauen, starten, testen

```bash
cmake --preset debug
cmake --build --preset debug
./build/debug/src/app/nebenkosten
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

GitHub Actions baut ihn bei jedem Push. Er liegt beim jeweiligen Lauf unter „Artifacts“, zusammen mit Bildern der Oberfläche unter Windows.
