# Nebenkostenabrechnung

Programm für private Vermieter, gebaut mit C++20, Qt 6.10 (QML) und SQLite. Planung und Entscheidungen stehen in [design_notes.md](design_notes.md).

## Bauen, starten, testen

```bash
cmake --preset debug
cmake --build --preset debug
./build/debug/src/app/nebenkosten
ctest --preset debug
```

Mit `--data-dir <Ordner>` startet das Programm mit eigenen Testdaten, ohne die echten Daten anzufassen.

## Aufbau

| Ordner | Inhalt |
|---|---|
| `src/core` | Datenbank und Rechenlogik, ohne Oberfläche |
| `src/app` | Programmstart und Verbindung zur Oberfläche |
| `src/app/qml` | Oberfläche; Farben und Maße in `Theme.qml` |
| `tests` | Automatische Tests |
| `installer` | Vorlage für den Windows-Installer |

## Windows-Installer

GitHub Actions baut ihn bei jedem Push. Er liegt beim jeweiligen Lauf unter „Artifacts“, zusammen mit Bildern der Oberfläche unter Windows.
