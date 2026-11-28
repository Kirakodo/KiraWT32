<?php
/* KeyLink-Bereich „Loader“: Firmware per USB im Browser installieren.
   Firmware aus dem neuesten GitHub Release (gespiegelt auf GitHub Pages), Installer: esptool-js. */
require_once __DIR__ . '/_kw.php';
echo kw_kopf();
?>
<div class="kw" id="kw-loader">
	<h2><i class="fas fa-microchip"></i> Firmware installieren</h2>
	<p class="text-muted">KiraWT32 für das WT32-SC01 · neueste Version <strong data-kw="version">…</strong> ·
		<a href="https://github.com/Kirakodo/KiraWT32/releases" target="_blank" rel="noopener">Releases auf GitHub</a></p>

	<div class="alert alert-danger" data-kw-kein-serial hidden>
		Dein Browser kann nicht auf USB zugreifen. Bitte <strong>Chrome</strong> oder <strong>Edge</strong> am Computer verwenden.
	</div>

	<ol>
		<li>Panel per USB-Kabel mit dem Computer verbinden.</li>
		<li><em>Gerät prüfen</em> klicken und den Anschluss wählen (meist „CP210x“ oder „USB Serial“). Chip und Flash werden erkannt, die passende Firmware wird ausgewählt.</li>
		<li>Firmware wählen (<em>Home Assistant</em> oder <em>Standard ohne HA</em>), <em>Installieren</em> klicken und warten, bis „Fertig“ erscheint. Danach bei <em>Panel einrichten</em> weitermachen.</li>
	</ol>

	<button type="button" class="btn btn-primary mb-3" data-kw="pruefen"><i class="fas fa-search"></i> Gerät prüfen</button>

	<div data-kw="geprueft" hidden>
		<div class="row g-2 mb-3" data-kw="scan"></div>
		<label class="form-label fw-semibold">Firmware wählen</label>
		<div class="row g-2 mb-3">
			<div class="col-md-6"><label class="border rounded p-3 h-100 d-block" style="cursor:pointer">
				<input class="form-check-input me-1" type="radio" name="kw-betriebsart" value="ha" data-kw="art-ha" checked>
				<strong>Home-Assistant-Firmware</strong><br>
				<span class="small text-muted">Zeigt deine HA-Dashboards an und steuert alles, was HA kann. Braucht Home Assistant und einen Token.</span>
			</label></div>
			<div class="col-md-6"><label class="border rounded p-3 h-100 d-block" style="cursor:pointer">
				<input class="form-check-input me-1" type="radio" name="kw-betriebsart" value="standard" data-kw="art-standard">
				<strong>Standard-Firmware (ohne HA)</strong><br>
				<span class="small text-muted">Eigenes Design aus dem <em>Designer</em>. Tasten und Anzeigen steuern direkt Relais/GPIO, MQTT- oder HTTP-Geräte.</span>
			</label></div>
		</div>
		<p class="small text-muted mb-3">Beides steckt in derselben Firmware. Die Wahl lässt sich später im Konfigurator ohne Neuinstallation ändern.</p>
		<div class="row g-2 align-items-end mb-2">
			<div class="col-sm-6 col-lg-4">
				<label class="form-label" for="kw-variante">Firmware-Variante (Speichergröße)</label>
				<select class="form-select" id="kw-variante" data-kw="variante"></select>
			</div>
		</div>
		<div class="form-check form-switch">
			<input class="form-check-input" type="checkbox" id="kw-loeschen" data-kw="loeschen">
			<label class="form-check-label" for="kw-loeschen">Einstellungen löschen (Neuinstallation)</label>
		</div>
		<div class="form-check form-switch mb-3">
			<input class="form-check-input" type="checkbox" id="kw-konsole" data-kw="konsole-an">
			<label class="form-check-label" for="kw-konsole">Konsole anzeigen</label>
		</div>
		<div class="d-flex flex-wrap gap-2">
			<button type="button" class="btn btn-success" data-kw="installieren"><i class="fas fa-download"></i> Installieren</button>
			<button type="button" class="btn btn-outline-secondary" data-kw="abbrechen">Abbrechen</button>
		</div>
	</div>

	<details class="mt-3"><summary>Backup der Einstellungen</summary>
		<p class="small text-muted mt-2 mb-2">Sichert alle Einstellungen des Panels (auch WLAN-Passwort und Token) als Datei, z. B. vor „Einstellungen löschen“. Danach lässt sich das Backup wieder einspielen.</p>
		<div class="d-flex flex-wrap gap-2">
			<button type="button" class="btn btn-outline-secondary" data-kw="backup"><i class="fas fa-file-download"></i> Backup speichern</button>
			<button type="button" class="btn btn-outline-secondary" data-kw="restore"><i class="fas fa-file-upload"></i> Backup einspielen</button>
			<input type="file" accept=".json,application/json" data-kw="backup-datei" hidden>
		</div>
	</details>

	<div class="mt-3" data-kw="fortschritt" hidden>
		<div class="progress mb-2"><div class="progress-bar" role="progressbar" style="width:0%" data-kw="balken"></div></div>
		<div data-kw="schritt" role="status"></div>
	</div>
	<pre class="kw-code mt-3" data-kw="konsole" hidden></pre>

	<p class="text-muted small mt-3 mb-0">Eingerichtete Panels holen neue Versionen automatisch aus GitHub, wenn „Updates automatisch“ an ist. Ohne „Einstellungen löschen“ bleiben WLAN, Token und alle anderen Einstellungen erhalten.</p>
</div>
