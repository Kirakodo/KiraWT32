<?php
/* KeyLink-Bereich „Layout“: Inhalt des Panels = normales Home-Assistant-Dashboard. Dazu Befehle, Ereignisse, MQTT. */
require_once __DIR__ . '/_kw.php';
echo kw_kopf();
?>
<div class="kw" id="kw-layout">
	<h2><i class="fas fa-th-large"></i> Dashboard in Home Assistant</h2>
	<p>Das Panel zeigt ein ganz normales HA-Dashboard. Änderungen im Dashboard erscheinen sofort auf dem Panel, ohne Neu-Flashen.</p>
	<ol>
		<li>In HA <em>Einstellungen → Dashboards → Dashboard hinzufügen → Neues Dashboard von Grund auf</em>.</li>
		<li>Dashboard öffnen. Die Adresse lautet dann z. B. <code>http://homeassistant.local:8123/<span data-kw-panelname>kirawt32-panel1</span></code>.</li>
		<li>Der Teil nach <code>8123/</code> muss dem <em>Panel-Namen</em> entsprechen. Ist er anders, im Konfigurator bei <em>Dashboard-Pfad</em> eintragen (<code>lovelace</code> = Standard-Übersicht).</li>
		<li>Karten hinzufügen und speichern. Jede Ansicht (Tab) wird eine Seite auf dem Panel. Änderungen erscheinen auf dem Panel sofort.</li>
	</ol>
	<div class="alert alert-info small">Automatisch erzeugte Dashboards gehen nicht. In dem Fall oben rechts ⋮ → <em>Dashboard bearbeiten</em> → <em>Kontrolle übernehmen</em>.</div>

	<h3 class="h6 fw-bold mt-4">Unterstützte Karten</h3>
	<div class="table-responsive"><table class="table table-sm">
		<tr><th>Karte in HA</th><th>auf dem Panel</th></tr>
		<tr><td>Kachel, Schaltfläche, Entität, Licht</td><td>Kachel je nach Gerät (Licht: lange drücken = Helligkeit/Farbe). Tipp-Aktionen „Aktion ausführen“ und „Navigieren“ zu einer Ansicht gehen.</td></tr>
		<tr><td>Entitäten, Glance, Entitäten-Filter</td><td>je Entität eine Kachel, Kopf-/Fußzeile (Graph, Knöpfe) inklusive</td></tr>
		<tr><td>Markdown</td><td>Text; Vorlagen wie <code>{{ states('sensor.x') }}</code> oder <code>{{ user }}</code> rechnet HA aus</td></tr>
		<tr><td>Anzeige (Gauge)</td><td>Rundanzeige mit Farbstufen</td></tr>
		<tr><td>Verlaufsdiagramm, Statistikdiagramm, Sensor mit Graph</td><td>Liniendiagramm (bis 4 Linien)</td></tr>
		<tr><td>Thermostat, Mediensteuerung, Alarmanlage, Wettervorhersage, Uhr</td><td>eigene Kacheln</td></tr>
		<tr><td>Bild, Bild-Entität, Bild-Glance, Kamera</td><td>Bild (JPG/PNG aus HA, z. B. <code>/local/…</code>) bzw. Kamerabild</td></tr>
		<tr><td>Bild-Elemente</td><td>Grundriss: Bild mit antippbaren Punkten an den Positionen aus HA</td></tr>
		<tr><td>Überschrift, Stapel, Raster, Bedingt, Abschnitte, Badges</td><td>übernommen, Sichtbarkeit und Bedingungen werden live ausgewertet</td></tr>
		<tr><td>Kalender, Aufgabenliste, Karte, Logbuch, Pflanze</td><td>als Kacheln (nächster Termin, offene Aufgaben, Personen …)</td></tr>
		<tr><td>Eigene Karten (HACS)</td><td>brauchen einen Browser: das Panel zeigt die enthaltenen Geräte als Kacheln</td></tr>
		<tr><td>Webseite, Energie-Karten</td><td>nicht möglich, es erscheint ein Hinweis</td></tr>
	</table></div>

	<h3 class="h6 fw-bold mt-4">Designvorschläge</h3>
	<ul class="small">
		<li><strong>Eigenes Dashboard je Panel</strong>, Adresse = Panel-Name. In der Seitenleiste ausblenden, dann stört es am PC nicht.</li>
		<li><strong>Ansicht „Abschnitte“</strong> mit <code>max_columns: 1</code>. Breite je Karte über „Layout“ → Spalten: 6 = halbe Breite, 12 = volle Breite.</li>
		<li><strong>Höchstens 6–8 Kacheln pro Ansicht</strong> (hochkant 2 Spalten, quer 3), dann muss man nicht scrollen. Lieber mehr Ansichten, eine pro Raum oder Thema.</li>
		<li><strong>Kurze Namen</strong> (bis ca. 14 Zeichen): „Küche“ statt „Küche Deckenlampe“.</li>
		<li><strong>Startseite</strong>: Uhr, Wetter und die 4 wichtigsten Schalter. Mit „Zur Startseite nach Sek.“ im Konfigurator springt das Panel dorthin zurück.</li>
		<li><strong>Nur zeigen, was wichtig ist</strong>: Sichtbarkeit nutzen, z. B. „Fenster offen“ nur, wenn es offen ist.</li>
		<li><strong>Bilder klein halten</strong>: JPG mit höchstens 480 × 320 Pixeln, z. B. ein Grundriss in <code>/config/www/</code>.</li>
		<li><strong>Navigation</strong>: Schaltfläche mit Tipp-Aktion „Navigieren“ springt auf dem Panel zur passenden Ansicht.</li>
	</ul>

	<h3 class="h6 fw-bold mt-4">Beispiele zum Kopieren</h3>
	<p class="small">In HA: Dashboard bearbeiten → <em>Ansicht hinzufügen</em> → oben rechts ⋮ → <em>Im YAML-Editor bearbeiten</em> → Beispiel einfügen → Entitäten anpassen → Speichern.</p>
	<details class="mb-2"><summary>Startseite</summary>
		<button type="button" class="btn btn-sm btn-outline-secondary my-2" data-kw-kopiere="kw-bsp-start"><i class="far fa-copy"></i> Kopieren</button>
		<pre class="kw-code" id="kw-bsp-start"># Ansicht „Start“: Begrüßung, Uhr, Wetter, wichtigste Schalter
title: Start
path: start
type: sections
max_columns: 1
header:
  card:
    type: markdown
    text_only: true
    content: &quot;## Hallo {{ user }}&quot;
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
          columns: 6</pre>
	</details>
	<details class="mb-2"><summary>Raum mit Klima</summary>
		<button type="button" class="btn btn-sm btn-outline-secondary my-2" data-kw-kopiere="kw-bsp-raum"><i class="far fa-copy"></i> Kopieren</button>
		<pre class="kw-code" id="kw-bsp-raum"># Ansicht „Klima“: Thermostat, Rollo, Verlauf, Fenster nur wenn offen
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
            state: &quot;on&quot;</pre>
	</details>
	<details class="mb-2"><summary>Energie und Sicherheit</summary>
		<button type="button" class="btn btn-sm btn-outline-secondary my-2" data-kw-kopiere="kw-bsp-energie"><i class="far fa-copy"></i> Kopieren</button>
		<pre class="kw-code" id="kw-bsp-energie"># Ansicht „Energie“: Gauge mit Farbstufen, Verlauf, Kamera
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
        entity: alarm_control_panel.haus</pre>
	</details>

	<h3 class="h6 fw-bold mt-4">Befehle aus Home Assistant</h3>
	<p>Ereignis <code>kirawt32_befehl</code>. Ohne <code>panel</code> gilt der Befehl für alle Panels.</p>
	<div class="table-responsive"><table class="table table-sm">
		<tr><th>aktion</th><th>weitere Felder</th></tr>
		<tr><td><code>popup</code></td><td><code>titel</code>, <code>text</code>, <code>dauer</code> (Sekunden, 0 = bis OK). Nur wenn erlaubt.</td></tr>
		<tr><td><code>seite</code></td><td><code>seite</code> (0 = erste)</td></tr>
		<tr><td><code>helligkeit</code></td><td><code>wert</code> 5–100</td></tr>
		<tr><td><code>neu_laden</code></td><td>Dashboard sofort neu laden</td></tr>
		<tr><td><code>sperren</code> / <code>wecken</code> / <code>schlafen</code></td><td>PIN-Sperre, Bildschirmschoner aus / an</td></tr>
		<tr><td><code>ausgang</code> / <code>pwm</code></td><td><code>pin</code>, <code>wert</code> (0/1 bzw. 0–100 %)</td></tr>
		<tr><td><code>update</code> / <code>neustart</code></td><td>Update von GitHub / Neustart</td></tr>
	</table></div>
<pre class="kw-code"><code>actions:
  - event: kirawt32_befehl
    event_data:
      panel: <span data-kw-panelname>kirawt32-panel1</span>   # weglassen = alle Panels
      aktion: popup
      titel: "Es klingelt"
      text: "Jemand steht vor der Tür."
      dauer: 30</code></pre>

	<h3 class="h6 fw-bold mt-4">Eingänge</h3>
	<p>Ein als Eingang eingestellter Pin löst bei jeder Änderung das Ereignis <code>kirawt32_eingang</code> aus (<code>panel</code>, <code>pin</code>, <code>name</code>, <code>wert</code>).</p>

	<h3 class="h6 fw-bold mt-4">MQTT</h3>
	<p>Mit MQTT erscheint das Panel unter <em>Einstellungen → Geräte</em> mit: Helligkeit, Display an/aus, Seite, Neustart, Neu laden, Update, WLAN-Signal, IP, Firmware, Bedienung und allen eingestellten Anschlüssen.</p>

	<details class="mt-4"><summary>Alternative: Layout-Datei statt Dashboard</summary>
		<p class="mt-2">Im Konfigurator <em>Inhalt → Layout-Datei</em> wählen. Datei <code>/config/www/kirawt32/<span data-kw-panelname>panel</span>.json</code> anlegen. Wird alle 30 Sekunden geprüft.</p>
		<div class="d-flex flex-wrap gap-2 mb-2">
			<button type="button" class="btn btn-sm btn-primary" data-kw="beispiel-kopieren"><i class="far fa-copy"></i> Beispiel kopieren</button>
			<button type="button" class="btn btn-sm btn-outline-secondary" data-kw="beispiel-laden"><i class="fas fa-download"></i> Als Datei herunterladen</button>
		</div>
		<pre class="kw-code" data-kw="beispiel"></pre>
		<p class="small">Typen: <code>licht</code>, <code>schalter</code>, <code>sensor</code>, <code>thermostat</code>, <code>rollo</code>, <code>media</code>, <code>kamera</code>, <code>alarm</code>, <code>wetter</code>, <code>uhr</code>, <code>szene</code>, <code>taste</code> (<code>dienst</code>, <code>daten</code>), <code>seite</code> (<code>ziel</code>), <code>text</code>. Felder: <code>entity</code>, <code>name</code>, <code>breite</code>, <code>hoehe</code>, <code>icon</code>.</p>
	</details>
</div>
<!-- kw-selbstupdate-test 2026-11-30 -->
