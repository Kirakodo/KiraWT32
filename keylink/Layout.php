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
		<li>Karten hinzufügen und speichern. Jede Ansicht (Tab) wird eine Seite auf dem Panel.</li>
	</ol>
	<div class="alert alert-info small">Automatisch erzeugte Dashboards gehen nicht. In dem Fall oben rechts ⋮ → <em>Dashboard bearbeiten</em> → <em>Kontrolle übernehmen</em>.</div>

	<h3 class="h6 fw-bold mt-4">Unterstützte Karten</h3>
	<div class="table-responsive"><table class="table table-sm">
		<tr><th>Karte in HA</th><th>auf dem Panel</th></tr>
		<tr><td>Kachel, Schaltfläche, Entität, Licht</td><td>Kachel je nach Gerät: Licht (Helligkeit/Farbe durch langes Drücken), Schalter, Sensor, Szene …</td></tr>
		<tr><td>Entitäten, Glance</td><td>je Entität eine Kachel, Titel als Überschrift</td></tr>
		<tr><td>Thermostat</td><td>Thermostat 2 × 2</td></tr>
		<tr><td>Mediensteuerung</td><td>Mediaplayer 2 × 2</td></tr>
		<tr><td>Bild-Entität, Bild-Glance</td><td>Kamera-Standbild</td></tr>
		<tr><td>Alarmanlage</td><td>Tastenfeld</td></tr>
		<tr><td>Wettervorhersage</td><td>Wetter</td></tr>
		<tr><td>Sensor, Anzeige, Verlauf</td><td>Sensorwert</td></tr>
		<tr><td>Uhr</td><td>Uhr 2 × 2</td></tr>
		<tr><td>Überschrift, Markdown</td><td>Text</td></tr>
		<tr><td>Stapel, Raster, Bedingt, Abschnitte</td><td>Inhalt wird übernommen</td></tr>
	</table></div>
	<p class="small text-muted">Andere Karten werden übersprungen. Schaltflächen mit Aktion „Aktion ausführen“ werden zu Tasten.</p>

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
