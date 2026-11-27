<?php
/* KeyLink-Bereich „Layout“: Anleitung für die Layout-Datei in Home Assistant + Beispiel + HA-Befehle. */
require_once __DIR__ . '/_kw.php';
echo kw_kopf();
?>
<div class="kw" id="kw-layout">
	<h2><i class="fas fa-th-large"></i> Layout in Home Assistant</h2>
	<ol>
		<li>In HA den Ordner <code>/config/www/kirawt32/</code> anlegen (z. B. mit dem Add-on <em>File editor</em> oder <em>Studio Code Server</em>).</li>
		<li>Darin die Datei <code><span data-kw-panelname>panel</span>.json</code> anlegen (Panel-Name aus dem Konfigurator) und das Beispiel einfügen.</li>
		<li>Die <code>entity</code>-Werte an deine Geräte anpassen und speichern. Das Panel lädt Änderungen innerhalb von 30 Sekunden, ohne Neu-Flashen.</li>
	</ol>
	<div class="kw-reihe">
		<button type="button" class="btn btn-primary" data-kw="beispiel-kopieren"><i class="far fa-copy"></i> Beispiel kopieren</button>
		<button type="button" class="btn btn-outline-secondary" data-kw="beispiel-laden"><i class="fas fa-download"></i> Als Datei herunterladen</button>
	</div>
	<pre data-kw="beispiel"></pre>

	<h3>Aufbau</h3>
	<table>
		<tr><th>Feld</th><th>Bedeutung</th></tr>
		<tr><td><code>navigation</code></td><td><code>"tabs"</code> (Leiste unten) oder <code>"wischen"</code></td></tr>
		<tr><td><code>spalten</code></td><td>Spalten pro Seite (Standard 2 hochkant, 3 quer), auch pro Seite</td></tr>
		<tr><td><code>zeilenhoehe</code></td><td>Höhe einer Rasterzeile in Pixeln (Standard 96), auch pro Seite</td></tr>
		<tr><td><code>startseite_nach</code></td><td>Sekunden ohne Bedienung bis zurück zur ersten Seite (0 = aus)</td></tr>
		<tr><td><code>sperre.pin</code></td><td>PIN-Sperre beim Bildschirmschoner oder per Befehl. Leer = keine Sperre.</td></tr>
		<tr><td><code>sperre.nach_sekunden</code></td><td>Zusätzlich sperren nach so vielen Sekunden ohne Bedienung</td></tr>
		<tr><td><code>seiten</code></td><td>Liste der Seiten: <code>{"titel": "…", "elemente": [ … ]}</code></td></tr>
	</table>

	<h3>Felder je Element</h3>
	<table>
		<tr><td><code>typ</code></td><td>Art des Elements (siehe unten). Fehlt er, wird er aus der Entity erkannt.</td></tr>
		<tr><td><code>entity</code></td><td>Entity-ID aus HA, z. B. <code>light.kueche</code></td></tr>
		<tr><td><code>name</code></td><td>Anzeigename (sonst der Name aus HA)</td></tr>
		<tr><td><code>breite</code> / <code>hoehe</code></td><td>Größe in Rasterfeldern (Standard 1 × 1)</td></tr>
		<tr><td><code>icon</code></td><td>licht, schalter, steckdose, ventilator, temperatur, feuchte, sonne, mond, wolke, haus, feuer, heizung, schloss, schild, alarm, kamera, video, szene, musik, glocke, info, wlan, zahnrad, farbe, energie, strom, schnee, rollo, warnung, wind, regen, pfeil</td></tr>
	</table>

	<h3>Element-Typen</h3>
	<table>
		<tr><th>typ</th><th>für</th><th>Bedienung / Extras</th></tr>
		<tr><td><code>licht</code></td><td>light.*</td><td>Tippen = an/aus. Lange drücken = Helligkeit, Farbtemperatur, Farben.</td></tr>
		<tr><td><code>schalter</code></td><td>switch, input_boolean, fan, lock …</td><td>Tippen = umschalten (Schloss: auf/zu)</td></tr>
		<tr><td><code>sensor</code></td><td>sensor, binary_sensor, person …</td><td><code>attribut</code> zeigt ein Attribut, <code>einheit</code> hängt eine Einheit an</td></tr>
		<tr><td><code>thermostat</code></td><td>climate.*</td><td>Ist/Soll, − / +. Ab <code>hoehe: 2</code> Modus-Knopf.</td></tr>
		<tr><td><code>rollo</code></td><td>cover.*</td><td>Auf / Stopp / Ab. Ab <code>hoehe: 2</code> Positions-Regler.</td></tr>
		<tr><td><code>media</code></td><td>media_player.*</td><td>Titel, Zurück / Play-Pause / Weiter. Ab <code>hoehe: 2</code> Lautstärke.</td></tr>
		<tr><td><code>kamera</code></td><td>camera.*</td><td>Standbild, <code>intervall</code> in Sekunden (Standard 10). Tippen = neu laden.</td></tr>
		<tr><td><code>alarm</code></td><td>alarm_control_panel.*</td><td>Tastenfeld: Zuhause / Weg / Aus (mit Code, falls nötig)</td></tr>
		<tr><td><code>wetter</code></td><td>weather.*</td><td>Zustand, Temperatur, Feuchte, Wind</td></tr>
		<tr><td><code>uhr</code></td><td>–</td><td>Uhrzeit und Datum (groß ab 2 × 2)</td></tr>
		<tr><td><code>szene</code></td><td>scene, script, button, automation</td><td>Tippen = ausführen</td></tr>
		<tr><td><code>taste</code></td><td>beliebiger Dienst</td><td><code>"dienst": "light.turn_on"</code>, optional <code>entity</code>, <code>"daten": {…}</code></td></tr>
		<tr><td><code>seite</code></td><td>–</td><td>Springt zur Seite <code>ziel</code> (0 = erste)</td></tr>
		<tr><td><code>text</code></td><td>–</td><td><code>text</code>, <code>groesse</code> (14/20/28/64), <code>ausrichtung</code> (links/mitte/rechts), <code>hintergrund</code></td></tr>
	</table>

	<h3>Befehle aus Home Assistant</h3>
	<p>Das Panel hört auf das Ereignis <code>kirawt32_befehl</code>. Ohne <code>panel</code> (oder mit <code>"alle"</code>) gilt der Befehl für alle Panels.</p>
	<table>
		<tr><th>aktion</th><th>weitere Felder</th></tr>
		<tr><td><code>popup</code></td><td><code>titel</code>, <code>text</code>, <code>dauer</code> (Sekunden, 0 = bis OK). Nur wenn im Konfigurator erlaubt.</td></tr>
		<tr><td><code>seite</code></td><td><code>seite</code> (0 = erste)</td></tr>
		<tr><td><code>helligkeit</code></td><td><code>wert</code> 5–100 (bis zum nächsten Neustart)</td></tr>
		<tr><td><code>neu_laden</code></td><td>Layout sofort neu laden</td></tr>
		<tr><td><code>sperren</code> / <code>wecken</code> / <code>schlafen</code></td><td>PIN-Sperre, Bildschirmschoner aus / an</td></tr>
		<tr><td><code>update</code> / <code>neustart</code></td><td>Update von devsven.de / Neustart</td></tr>
	</table>
	<p><strong>Beispiel: Popup, wenn es klingelt</strong></p>
<pre><code>automation:
  - alias: "Panel: Klingel"
    triggers:
      - trigger: state
        entity_id: binary_sensor.klingel
        to: "on"
    actions:
      - event: kirawt32_befehl
        event_data:
          panel: flur          # weglassen = alle Panels
          aktion: popup
          titel: "Es klingelt"
          text: "Jemand steht vor der Tür."
          dauer: 30</code></pre>
</div>
