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
- Automatische Updates über GitHub Pages

## Ordner

| Ordner | Inhalt |
| --- | --- |
| `firmware/` | PlatformIO-Projekt (Arduino, LVGL 9, LovyanGFX, ArduinoJson, WebSockets) |
| `keylink/` | KeyLink-Karten für devsven.de (`SUBPAGES/keylink/WT32/`): Loader, Konfigurator, Layout |
| `pages/` | Wird mit der Firmware auf GitHub Pages veröffentlicht: Installer (ESP Web Tools), Skript, Stil |
| `tools/` | `package.sh` (Ordner für Pages und devsven.de bauen), `gen_fonts.sh` (Schriften) |

## Bauen und Veröffentlichen

Jeder Push nach `main` baut die Firmware und veröffentlicht sie auf GitHub Pages:
`https://kirakodo.github.io/KiraWT32/firmware/manifest.json`. Der Loader auf devsven.de und die
automatischen Updates holen die Firmware von dort. Auf devsven.de liegen nur die PHP-Karten aus `keylink/`.

Panels mit „Updates automatisch“ installieren eine neue Version nur, wenn die Nummer in `VERSION` steigt.

Lokal: `cd firmware && pio run -t upload`.

## Layout

Siehe Bereich „Layout“ auf der KeyLink-Seite (`keylink/Layout.php`).
