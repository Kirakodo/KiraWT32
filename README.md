# KiraWT32

Eigene Firmware für das **WT32-SC01** (ESP32-WROVER-B, 4 MB Flash, 8 MB PSRAM, ST7796 320×480, FT6336U Touch) als
**Home-Assistant-Panel**. Das Layout liegt als JSON-Datei in Home Assistant und lässt sich ohne Neu-Flashen ändern.

- Installieren und einrichten im Browser: **https://devsven.de/Key/WT32**
- Verbindung zu HA über die WebSocket-API (Langzeit-Token), keine Automationen nötig
- Elemente: Licht (Helligkeit, Farbe, Farbtemperatur), Schalter, Sensor, Thermostat, Rollo, Mediaplayer,
  Kamera-Standbild, Alarmanlage, Wetter, Uhr, Szene/Skript, beliebiger Dienst, Seitenwechsel, Text
- Mehrere Seiten (Tabs oder Wischen), mehrere Panels mit eigenem Layout
- Design hell/dunkel/automatisch (nach `sun.sun`), Nachtdimmung, Bildschirmschoner, PIN-Sperre
- Popups und Befehle aus HA über das Ereignis `kirawt32_befehl`
- Automatische Updates über devsven.de

## Ordner

| Ordner | Inhalt |
| --- | --- |
| `firmware/` | PlatformIO-Projekt (Arduino, LVGL 9, LovyanGFX, ArduinoJson, WebSockets) |
| `web/keylink/WT32/` | KeyLink-Bereiche Loader, Konfigurator, Layout (= `SUBPAGES/keylink/WT32/` auf devsven.de) |
| `web/firmware/WT32/` | Öffentliche Dateien: Installer-Skripte, Stil, Skript (= `/firmware/WT32/`, Firmware kommt vom Build dazu) |
| `tools/` | `package.sh` (Upload-Ordner mit Firmware bauen), `gen_fonts.sh` (Schriften) |
| `.github/workflows/` | Baut bei jedem Push die Firmware und den fertigen Loader-Ordner |

## Bauen

GitHub Actions baut bei jedem Push nach `main`. Unter **Actions → letzter Lauf → Artifacts** liegt
`WT32-Upload-<version>`. Darin liegen die Ordner genau wie auf dem Server:
`SUBPAGES/keylink/WT32/` und `firmware/WT32/`.

Ein Release mit neuer Versionsnummer: `VERSION` anpassen, dann Tag `v<version>` pushen.
Panels mit „Updates automatisch“ holen sich die neue Version innerhalb von 6 Stunden.

Lokal: `cd firmware && pio run -t upload`.

## Layout

Siehe Bereich „Layout“ auf der KeyLink-Seite (`web/keylink/WT32/Layout.php`).
