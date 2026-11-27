<?php
/* KeyLink-Bereich „Konfigurator“: Einstellungen per Web Serial (USB) lesen und schreiben. */
require_once __DIR__ . '/_kw.php';
echo kw_kopf();
?>
<div class="kw" id="kw-konfigurator">
	<h2><i class="fas fa-sliders-h"></i> Panel einrichten</h2>
	<p class="kw-leise">Verbindet sich per USB mit dem Panel und liest die aktuellen Einstellungen.</p>

	<div class="kw-reihe">
		<button type="button" class="btn btn-primary" data-kw="verbinden"><i class="fas fa-plug"></i> Mit Panel verbinden</button>
		<button type="button" class="btn btn-outline-secondary" data-kw="trennen" hidden>Trennen</button>
		<span class="kw-badge" data-kw="status">nicht verbunden</span>
	</div>
	<div class="kw-infos" data-kw="geraet" hidden></div>

	<form class="kw-form" data-kw="form" hidden autocomplete="off">
		<fieldset>
			<legend>WLAN</legend>
			<label class="form-label">Netzwerk (SSID)</label>
			<div class="input-group mb-3">
				<input class="form-control" name="wlan_ssid" list="kw-netze" required>
				<button type="button" class="btn btn-outline-secondary" data-kw="scan">Suchen</button>
			</div>
			<datalist id="kw-netze"></datalist>
			<label class="form-label">Passwort</label>
			<input class="form-control" name="wlan_passwort" type="password" placeholder="leer lassen = unverändert">
		</fieldset>

		<fieldset>
			<legend>Home Assistant</legend>
			<label class="form-label">Adresse</label>
			<input class="form-control mb-3" name="ha_url" placeholder="http://192.168.1.10:8123" required>
			<label class="form-label">Langzeit-Token</label>
			<input class="form-control" name="ha_token" type="password" placeholder="leer lassen = unverändert">
			<details class="kw-hilfe"><summary>Wie bekomme ich den Token?</summary>
				<ol>
					<li>In Home Assistant unten links auf deinen Namen (Profil) klicken.</li>
					<li>Reiter <em>Sicherheit</em> öffnen, ganz unten <em>Token erstellen</em>.</li>
					<li>Name z. B. „WT32 Panel“, Token kopieren und hier einfügen.</li>
				</ol>
			</details>
			<label class="form-label">Panel-Name</label>
			<input class="form-control" name="panel_name" pattern="[a-z0-9_\-]+" placeholder="z. B. wohnzimmer">
			<p class="kw-leise kw-klein">Layout-Datei in HA: <code>/config/www/kirawt32/<span data-kw-panelname>panel</span>.json</code></p>
		</fieldset>

		<fieldset>
			<legend>Anzeige</legend>
			<label class="form-label">Ausrichtung</label>
			<select class="form-select mb-3" name="ausrichtung">
				<option value="0">Hochformat (USB unten)</option>
				<option value="1">Querformat</option>
				<option value="2">Hochformat gedreht</option>
				<option value="3">Querformat gedreht</option>
			</select>
			<label class="form-label">Design</label>
			<select class="form-select mb-3" name="theme">
				<option value="auto">Automatisch (dunkel nach Sonnenuntergang)</option>
				<option value="hell">Hell</option>
				<option value="dunkel">Dunkel</option>
			</select>
			<label class="form-label">Helligkeit <span class="kw-wert" data-fuer="helligkeit"></span></label>
			<input class="form-range" name="helligkeit" type="range" min="5" max="100">
		</fieldset>

		<fieldset>
			<legend>Nachts dimmen</legend>
			<div class="form-check form-switch mb-3"><input class="form-check-input" name="nacht_aktiv" type="checkbox" id="kw-nacht"><label class="form-check-label" for="kw-nacht">Nachtmodus aktiv</label></div>
			<div class="row g-3 mb-3">
				<div class="col"><label class="form-label">von</label><input class="form-control" name="nacht_von" type="time"></div>
				<div class="col"><label class="form-label">bis</label><input class="form-control" name="nacht_bis" type="time"></div>
			</div>
			<label class="form-label">Helligkeit nachts <span class="kw-wert" data-fuer="nacht_helligkeit"></span></label>
			<input class="form-range" name="nacht_helligkeit" type="range" min="0" max="100">
		</fieldset>

		<fieldset>
			<legend>Bildschirmschoner</legend>
			<label class="form-label">Art</label>
			<select class="form-select mb-3" name="schoner_modus">
				<option value="uhr">Uhr anzeigen</option>
				<option value="dunkel">Nur abdunkeln</option>
				<option value="schwarz">Display aus</option>
				<option value="aus">Kein Bildschirmschoner</option>
			</select>
			<label class="form-label">Startet nach (Sekunden)</label>
			<input class="form-control mb-3" name="schoner_sekunden" type="number" min="0" max="7200" step="10">
			<label class="form-label">Helligkeit im Schoner <span class="kw-wert" data-fuer="schoner_helligkeit"></span></label>
			<input class="form-range" name="schoner_helligkeit" type="range" min="0" max="100">
		</fieldset>

		<fieldset>
			<legend>Funktionen</legend>
			<div class="form-check form-switch mb-2"><input class="form-check-input" name="popups" type="checkbox" id="kw-popups"><label class="form-check-label" for="kw-popups">Popups aus Home Assistant anzeigen</label></div>
			<div class="form-check form-switch mb-3"><input class="form-check-input" name="ota_auto" type="checkbox" id="kw-ota"><label class="form-check-label" for="kw-ota">Updates automatisch über devsven.de installieren</label></div>
			<details class="kw-hilfe"><summary>Erweitert</summary>
				<label class="form-label">Update-Adresse</label><input class="form-control mb-3" name="ota_url">
				<label class="form-label">Zeitzone (POSIX)</label><input class="form-control mb-3" name="zeitzone">
				<label class="form-label">Layout-Pfad in HA</label><input class="form-control" name="layout_pfad">
			</details>
		</fieldset>

		<div class="kw-reihe">
			<button type="submit" class="btn btn-success"><i class="fas fa-save"></i> Speichern</button>
			<button type="button" class="btn btn-outline-secondary" data-kw="update">Nach Update suchen</button>
			<button type="button" class="btn btn-outline-secondary" data-kw="layout">Layout neu laden</button>
			<button type="button" class="btn btn-outline-secondary" data-kw="neustart">Neustart</button>
			<button type="button" class="btn btn-outline-danger" data-kw="reset">Werkseinstellungen</button>
		</div>
		<p class="kw-meldung" data-kw="meldung" role="status"></p>
	</form>

	<details class="kw-hilfe kw-protokoll"><summary>Protokoll (Ausgaben des Panels)</summary><pre class="kw-code" data-kw="log"></pre></details>
</div>
