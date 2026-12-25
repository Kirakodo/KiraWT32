# KiraWT32

Eigene Firmware für das **WT32-SC01** (ESP32, 4 oder 16 MB Flash, 8 MB PSRAM, ST7796 320×480, FT6336U Touch) mit zwei Betriebsarten:

- **Home Assistant**: Das Panel zeigt ein ganz normales HA-Dashboard. Änderungen erscheinen sofort, ohne Neu-Flashen.
- **Standard (ohne HA)**: eigenes Design aus dem **Designer**. Tasten, Schalter, Regler und Anzeigen steuern direkt
  Relais/GPIO, MQTT- oder HTTP-Geräte (z. B. Tasmota, Shelly).

Beides steckt in derselben Firmware, umschalten geht jederzeit im Konfigurator.

**Aktuelle Version: 0.9.0** (siehe [Releases](https://github.com/Kirakodo/KiraWT32/releases)). Stand: alle Funktionen sind
gebaut, aber noch nicht auf dem echten Board getestet.

**Installieren und einrichten im Browser (Chrome/Edge, USB): https://devsven.de/Key/WT32**

![Panel-Ansicht: HA-Dashboard und NeonPlan 3D (Mockup)](docs/img/mockup-panel.svg)

*Gezeichnete Vorschau (Mockup), kein Foto vom echten Gerät.*

![Übersicht: Browser, Panel, Home Assistant, Geräte, GitHub](docs/img/architektur.svg)

## Funktionen

- **Normale HA-Dashboards**: Adresse = Panel-Name, z. B. `http://homeassistant.local:8123/kirawt32-panel1`.
  Der Panel-Name ist auch der Gerätename im Router.
- **Fast alle Standardkarten** (Tabelle unten), Markdown-Vorlagen rechnet HA aus, Diagramme aus Verlauf und Statistik.
- **Verbindung** über die HA-WebSocket-API mit Langzeit-Token, keine Automationen oder Add-ons nötig.
- **Anzeige**: hell/dunkel/automatisch (nach `sun.sun`), Nachtdimmung, Bildschirmschoner (Uhr, springendes Haus,
  Abdunkeln, Display aus), PIN-Sperre, Rücksprung zur Startseite.
- **Befehle aus HA** über das Ereignis `kirawt32_befehl` (Popup, Seite, Helligkeit, Sperren, Wecken, Ausgänge …).
- **MQTT** (optional): Panel erscheint als Gerät in HA mit Helligkeit, Display, Seite, Neustart, Update, WLAN-Signal …
- **Anschlüsse (GPIO)**: freie Pins als Eingang, Relais-Ausgang, PWM oder Analog.
- **Updates** automatisch aus GitHub Releases (Intervall einstellbar) oder per „Jetzt updaten“.
- **Backup**: alle Einstellungen als Datei sichern und wieder einspielen (Loader und Konfigurator).
- Alles wird im Browser eingestellt, **per USB oder WLAN** (Konfigurator, Designer). Auf dem Gerät gibt es keine
  Einstellseite, nur ein kleines Brückenfenster für die WLAN-Verbindung.

## Installation

![Ablauf: Anschließen, Loader, Konfigurator, Inhalt](docs/img/ablauf.svg)

1. Panel per USB an den PC, https://devsven.de/Key/WT32 in Chrome oder Edge öffnen.
2. **Loader**: „Gerät prüfen“ erkennt Chip und Flash und wählt die passende Variante (4 MB oder 16 MB), dann „Installieren“.
   Unter „Version“ lässt sich auch eine ältere Version wählen oder eine eigene/fremde Firmware-Datei (.bin, z. B. Tasmota, ESPHome) hochladen. Die Startadresse wird erkannt (Komplettabbild 0x0, App 0x10000).
   Ohne „Einstellungen löschen“ bleiben WLAN, Token usw. erhalten.
3. **Panel einrichten**: verbinden, WLAN aus der Liste wählen, HA-Adresse, Langzeit-Token und Panel-Name eintragen, speichern.
4. In HA ein Dashboard mit der Adresse = Panel-Name anlegen (siehe unten).

| Loader | Konfigurator (Panel einrichten) |
| --- | --- |
| ![Loader](docs/img/loader.png) | ![Konfigurator](docs/img/konfigurator.png) |

*Bildschirmfotos der Web-Seiten, ohne verbundenes Panel.*

## Standard-Betrieb und Designer

Im Loader „Standard-Firmware (ohne HA)“ wählen oder im Konfigurator die Betriebsart umstellen. Dann im **Designer**:

![Designer mit Seitenvorlage „Start: Uhr + 4 Schalter“](docs/img/designer.png)


- Elemente frei platzieren (ziehen, Größe an der Ecke ändern, 4-px-Raster), mehrere Seiten, Hintergrundfarbe je Seite,
  Kopfzeile ein/aus, Hoch- oder Querformat.
- Elemente: Taste, Schalter, Regler, Plus/Minus (Sollwert), Seitenwechsel, Wert, Rundanzeige, Balken, Verlauf,
  Statuslampe, Text, Uhr, Wetter (Open-Meteo, ohne Anmeldung), Fläche, Bild.
- **Geräte-Assistenten**: Gerät wählen, IP eintragen, Funktion wählen – Adressen, Befehle und Statusabfrage werden
  automatisch eingetragen. Shelly (Gen1 und Plus/Pro/Gen3), Tasmota (HTTP und MQTT), WLED, Philips Hue (Kopplung
  über das Panel), Sonoff DIY, Zigbee2MQTT, ioBroker (simple-api), Relais/Eingänge am Panel, Webhook/Node-RED.
  Bosch Smart Home/Alarm geht nicht direkt (Client-Zertifikat bzw. eigenes Protokoll), nur über ioBroker oder HA per MQTT.
- Übersichtlich: Reiter Elemente/Geräte/Vorlagen/Ebenen, Eigenschaften in Abschnitten, Ausrichten, Rückgängig.
- **Aktionen**: GPIO/Relais (an, aus, umschalten, PWM), MQTT-Nachricht, HTTP-Aufruf (GET/POST/PUT), Seite wechseln,
  Panel-Befehl (Helligkeit, Display aus/an, Sperren, Neu laden, Update, Neustart). Platzhalter `{wert}`, `{wert255}`, `{wert254}`, `{an}`, `{AN}`, `{an01}`.
- **Anzeige-Werte** aus MQTT, per HTTP-Abfrage im Intervall (JSON-Schlüssel wie `AM2301.Temperature`,
  `lights.1.state.on`, Alternativen mit `|`) oder von einem GPIO-Pin. HTTP läuft im Hintergrund, das Display ruckelt nicht.
- **Vorlagen**: Relais-Schalter, Dimmer (PWM), Temperatur (MQTT), Tasmota (HTTP/MQTT), Shelly, Rollladen,
  Tür-Kontakt, Uhr, Helligkeit, Navigation, Titelleiste und ganze Seiten.
- Übertragen per USB oder WLAN, „Vom Panel laden“, Export/Import als Datei. Das Design liegt im Panel-Speicher
  (`/layout.json`, Bilder als JPEG).

Per MQTT nimmt das Panel Befehle unter `<Panel-Name>/befehl` an (gleiches JSON wie `kirawt32_befehl`).

## WLAN-Zugriff

Konfigurator und Designer können sich per WLAN verbinden: Adresse des Panels eingeben (IP oder `Panelname.local`),
„Per WLAN verbinden“. Weil devsven.de über HTTPS läuft und das Panel nur HTTP kann, öffnet sich ein kleines Fenster
vom Panel, das die Daten durchreicht (Pop-ups erlauben). Es nimmt nur Befehle von devsven.de und dieser GitHub-Seite an.
Abschaltbar und mit optionalem Kennwort unter *Konfigurator → Funktionen*. Die Ersteinrichtung (WLAN-Daten) geht nur per USB.

## Dashboard in Home Assistant

1. *Einstellungen → Dashboards → Dashboard hinzufügen → Neues Dashboard von Grund auf*.
2. Adresse (Teil nach `:8123/`) = Panel-Name. Sonst im Konfigurator bei „Dashboard-Pfad“ eintragen
   (`lovelace` = Standard-Übersicht).
3. Jede Ansicht wird eine Seite auf dem Panel. Automatisch erzeugte Dashboards gehen nicht: *Dashboard bearbeiten →
   Kontrolle übernehmen*.

### Unterstützte Karten

| Karte in HA | auf dem Panel |
| --- | --- |
| Kachel, Schaltfläche, Entität, Licht | Kachel je nach Gerät, Tipp-Aktionen „Aktion ausführen“ und „Navigieren“ |
| Entitäten, Glance, Entitäten-Filter | je Entität eine Kachel, Kopf-/Fußzeile inklusive |
| Markdown | Text, Vorlagen (`{{ states('sensor.x') }}`, `{{ user }}`) rechnet HA aus |
| Anzeige (Gauge) | Rundanzeige mit Farbstufen |
| Verlaufs-/Statistikdiagramm, Sensor mit Graph | Liniendiagramm, bis 4 Linien |
| Thermostat, Mediensteuerung, Alarmanlage, Wetter, Uhr | eigene Kacheln |
| Bild, Bild-Entität, Bild-Glance, Kamera | Bild (JPG/PNG aus HA) bzw. Kamerabild |
| Bild-Elemente | Grundriss mit antippbaren Punkten |
| Überschrift, Stapel, Raster, Bedingt, Abschnitte, Badges, Sichtbarkeit | übernommen, Bedingungen live |
| Kalender, Aufgabenliste, Karte, Logbuch, Pflanze | als Kacheln |
| NeonPlan 3D (`custom:neonplan3d-card`) | Grundriss nativ: Räume, Wände, Türen/Fenster, Lampen und Geräte antippbar, 2D/3D und Drehen, Etagen-Knöpfe |
| Andere eigene Karten (HACS) | brauchen einen Browser: enthaltene Geräte als Kacheln |
| Webseite, Energie-Karten | nicht möglich, Hinweis auf dem Panel |

### NeonPlan 3D

Die Karte selbst läuft nur im Browser. Das Panel holt den Plan deshalb direkt aus der NeonPlan-Integration (WebSocket `neonplan3d/building/get`) und zeichnet ihn selbst. Nichts extra einrichten: NeonPlan-Karte ins Panel-Dashboard legen, fertig.

- Gelesen werden `plan`, `floor`, `room`, `rooms`, `template`, `theme` (`neon`, `blueprint`, `day`) und `accent`.
- Lampen und Geräte aus dem Plan (Platzierungen und Möbel mit Entität) sind Punkte: Tippen schaltet. Eingeschaltete Lampen färben ihren Raum in Lichtfarbe.
- Offene Tür-/Fensterkontakte werden rot, Raumtemperatur (Raum-Klima im Editor) steht unter dem Raumnamen.
- Oben: Etagen (ohne feste Etage), 2D/3D, Drehen. Änderungen im NeonPlan-Editor erscheinen sofort.
- Möbel, Dach, Außenbereich und Kameras zeigt das Panel nicht.

Drei Darstellungen, Einstellung **NeonPlan 3D** im Konfigurator (je Karte überschreibbar mit `kirawt32_modus: nativ | liste | bild`):

| Darstellung | Was passiert |
|---|---|
| Grundriss 3D/2D (`nativ`, Standard) | wie oben, Knopf oben wechselt 3D → 2D → Liste |
| Kacheln (`liste`) | alle Geräte aus dem Plan als Knöpfe, nach Etage und Raum |
| Bild (`bild`) | Screenshot der echten Karte, alle *n* Sekunden neu (nicht antippbar). Quelle (`neonplan_bild` bzw. `kirawt32_bild`): leer = [Puppet-Add-on](https://github.com/balloob/home-assistant-addons/tree/main/puppet) auf Port 10000 mit der aktuellen Ansicht, sonst `camera.…`/`image.…`, `:10000/pfad` oder `http://…`. Am besten eine eigene HA-Ansicht vom Typ „Panel“ nur mit der NeonPlan-Karte anlegen. Das Laden hält die Anzeige kurz an. |

### Designvorschläge

- Eigenes Dashboard je Panel, in der Seitenleiste ausblenden.
- Ansicht „Abschnitte“ mit `max_columns: 1`. Breite je Karte über `grid_options.columns`: 6 = halbe, 12 = volle Breite.
- Höchstens 6–8 Kacheln pro Ansicht (hochkant 2 Spalten, quer 3). Lieber eine Ansicht pro Raum oder Thema.
- Kurze Namen (bis ca. 14 Zeichen).
- Startseite mit Uhr, Wetter und den 4 wichtigsten Schaltern, im Konfigurator „Zur Startseite nach Sek.“ setzen.
- Sichtbarkeit nutzen: z. B. „Fenster offen“ nur zeigen, wenn es offen ist.
- Bilder klein halten (JPG höchstens 480 × 320), z. B. Grundriss in `/config/www/` für eine Bild-Elemente-Karte.
- Schaltfläche mit Tipp-Aktion „Navigieren“ springt zu einer anderen Ansicht.

Beispiele (in HA: *Dashboard bearbeiten → Ansicht hinzufügen → ⋮ → Im YAML-Editor bearbeiten*):

<details><summary>Startseite</summary>

```yaml
# Ansicht „Start“: Begrüßung, Uhr, Wetter, wichtigste Schalter
title: Start
path: start
type: sections
max_columns: 1
header:
  card:
    type: markdown
    text_only: true
    content: "## Hallo {{ user }}"
sections:
  - cards:
      - type: clock
      - type: weather-forecast
        entity: weather.forecast_home
        grid_options:
          columns: 12
      - type: tile
        entity: light.wohnzimmer
        name: Wohnzimmer
        grid_options:
          columns: 6
      - type: tile
        entity: light.kueche
        name: Küche
        grid_options:
          columns: 6
      - type: tile
        entity: switch.kaffeemaschine
        name: Kaffee
        grid_options:
          columns: 6
      - type: button
        name: Klima
        icon: mdi:thermometer
        tap_action:
          action: navigate
          navigation_path: /kirawt32-panel1/klima
        grid_options:
          columns: 6
```

</details>

<details><summary>Raum mit Klima</summary>

```yaml
# Ansicht „Klima“: Thermostat, Rollo, Verlauf, Fenster nur wenn offen
title: Klima
path: klima
type: sections
max_columns: 1
sections:
  - cards:
      - type: heading
        heading: Wohnzimmer
      - type: thermostat
        entity: climate.wohnzimmer
      - type: tile
        entity: cover.wohnzimmer
        name: Rollo
        grid_options:
          columns: 6
      - type: tile
        entity: sensor.wohnzimmer_luftfeuchtigkeit
        name: Feuchte
        grid_options:
          columns: 6
      - type: history-graph
        title: Temperatur 24 h
        hours_to_show: 24
        entities:
          - sensor.wohnzimmer_temperatur
          - sensor.aussentemperatur
      - type: tile
        entity: binary_sensor.fenster_wohnzimmer
        name: Fenster offen!
        visibility:
          - condition: state
            entity: binary_sensor.fenster_wohnzimmer
            state: "on"
```

</details>

<details><summary>Energie und Sicherheit</summary>

```yaml
# Ansicht „Energie“: Gauge mit Farbstufen, Verlauf, Kamera
title: Haus
path: haus
type: sections
max_columns: 1
sections:
  - cards:
      - type: gauge
        entity: sensor.hausverbrauch
        name: Verbrauch
        min: 0
        max: 5000
        severity:
          green: 0
          yellow: 2000
          red: 3500
        grid_options:
          columns: 6
      - type: gauge
        entity: sensor.pv_leistung
        name: PV
        min: 0
        max: 8000
        grid_options:
          columns: 6
      - type: statistics-graph
        title: Strom 7 Tage
        days_to_show: 7
        entities:
          - sensor.hausverbrauch_energie
      - type: picture-entity
        entity: camera.haustuer
        name: Haustür
      - type: alarm-panel
        entity: alarm_control_panel.haus
```

</details>

## Befehle aus Home Assistant

Ereignis `kirawt32_befehl`, Feld `panel` weglassen = alle Panels.

| aktion | Felder |
| --- | --- |
| `popup` | `titel`, `text`, `dauer` (s, 0 = bis OK) |
| `seite` | `seite` (0 = erste) |
| `helligkeit` | `wert` 5–100 |
| `neu_laden` | Dashboard neu laden |
| `sperren` / `wecken` / `schlafen` | PIN-Sperre, Bildschirmschoner aus / an |
| `ausgang` / `pwm` | `pin`, `wert` (0/1 bzw. 0–100 %) |
| `update` / `neustart` | Update von GitHub / Neustart |

Eingänge lösen `kirawt32_eingang` aus (`panel`, `pin`, `name`, `wert`).

## Updates

- Automatisch: 60 s nach dem Start, danach im eingestellten Intervall (Standard 6 h), nur wenn niemand bedient.
- Manuell: Konfigurator → Funktionen → „Jetzt prüfen“ / „Jetzt updaten“, oder Befehl `update`.
- Neue Version veröffentlichen: Nummer in `VERSION` erhöhen und nach `main` pushen. GitHub Actions baut beide
  Varianten und legt ein Release `v<VERSION>` an. Ohne neue Nummer wird nur gebaut, nicht veröffentlicht.

## Web-Seiten (Keylink) und Auto-Update

Die Bedienung im Browser besteht aus vier Karten unter https://devsven.de/Key/WT32:

| Karte | Aufgabe |
| --- | --- |
| Loader | Firmware flashen: HA- oder Standard-Firmware, Version wählen, eigene .bin hochladen, Backup |
| Konfigurator | Panel einrichten (WLAN, HA, MQTT, Anzeige, GPIO, NeonPlan, Updates), per USB oder WLAN |
| Designer | Design für den Standard-Betrieb |
| Layout | Layout-JSON als Alternative zum HA-Dashboard |

Die Karten sind dünne PHP-Hüllen (`keylink/`), Skripte und Firmware kommen von GitHub Pages
(https://kirakodo.github.io/KiraWT32/).

Auf devsven.de laufen sie über `web/firmware.php` (liegt dort unter `/_scripts/php/keylink/wt32/`), weil die
Sicherheitsregel der Website fremde Skripte sperrt. Neue Skripte und Firmware erscheinen so nach einem Push auf `main` von selbst.

**PHP-Dateien** (`keylink/`, `web/`) werden aus Sicherheitsgründen nicht automatisch übernommen. `keylink/_update.php` meldet
Änderungen nur in `_update.log`, hochgeladen wird von Hand.

## Ordner

| Ordner | Inhalt |
| --- | --- |
| `firmware/` | PlatformIO-Projekt (Arduino, LVGL 9, LovyanGFX, ArduinoJson, WebSockets, PubSubClient); Umgebungen `wt32-sc01` (4 MB) und `wt32-sc01-16mb` |
| `keylink/` | KeyLink-Karten für devsven.de (`SUBPAGES/keylink/WT32/`): Loader, Konfigurator, Designer, Layout |
| `web/` | `firmware.php`: reicht Skripte und Firmware über devsven.de durch |
| `pages/` | GitHub Pages: Skript, Designer, Stil, Installer (esptool-js); Firmware wird aus dem neuesten Release gespiegelt |
| `docs/img/` | Bilder für dieses README |
| `.github/workflows/` | `build.yml` (Firmware bauen, Release, Pages), `keylink-liste.yml` (Prüfsummenliste der Karten) |
| `tools/` | `package.sh` (Release-Dateien, Pages, KeyLink), `gen_fonts.sh` (Schriften) |

Lokal bauen: `cd firmware && pio run -e wt32-sc01` (bzw. `-e wt32-sc01-16mb`).
