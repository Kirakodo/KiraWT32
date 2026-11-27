<?php
/* KiraWT32 – Loader & Konfiguration (devsven.de/Key/WT32 → /Page/WT32/)
   Eigene Seite unter SUBPAGES/link/WT32/. Nur RELATIVE Links verwenden. */
$seite = json_decode((string)@file_get_contents(__DIR__ . '/_system/seite.json'), true) ?: [];
$h = function ($s) { return htmlspecialchars((string)$s, ENT_QUOTES, 'UTF-8'); };
$titel = (string)($seite['titel'] ?? 'KiraWT32');
$host = strtolower(preg_replace('/^www\.|:\d+$/', '', (string)($_SERVER['HTTP_HOST'] ?? '')));
$weitere = array_map('strtolower', (array)($seite['weitere_domains'] ?? []));
$sichtbar = is_file(__DIR__ . '/_system/sichtbar' . (in_array($host, $weitere, true) ? '@' . $host : '') . '.flag');
$version = trim((string)@file_get_contents(__DIR__ . '/firmware/version.txt')) ?: 'unbekannt';
$v = function ($f) { return (int)@filemtime(__DIR__ . '/' . $f); };
?>
<!DOCTYPE html>
<html lang="de">
<head>
	<meta charset="utf-8">
	<meta name="viewport" content="width=device-width, initial-scale=1">
	<meta name="description" content="Eigene Firmware für das WT32-SC01 als Home-Assistant-Panel: installieren und einrichten im Browser.">
	<meta name="robots" content="<?= $sichtbar ? 'index, follow' : 'noindex, nofollow, noimageindex, noarchive' ?>">
	<title><?= $h($titel) ?> – Loader</title>
	<link rel="stylesheet" href="style.css?v=<?= $v('style.css') ?>">
	<script type="module" src="esp-web-tools/install-button.js"></script>
</head>
<body>
<main class="wrap">
	<header class="kopf">
		<div class="logo" aria-hidden="true">WT</div>
		<div>
			<h1>KiraWT32</h1>
			<p class="leise">Home-Assistant-Panel für das WT32-SC01 · Firmware <strong><?= $h($version) ?></strong></p>
		</div>
	</header>

	<div id="kein-serial" class="hinweis warn" hidden>
		Dein Browser kann nicht auf USB zugreifen. Bitte <strong>Chrome</strong> oder <strong>Edge</strong> am Computer verwenden.
	</div>

	<section class="karte">
		<h2><span class="nr">1</span> Firmware installieren</h2>
		<ol class="schritte">
			<li>Panel per USB-Kabel mit dem Computer verbinden.</li>
			<li>Auf <em>Installieren</em> klicken und den Anschluss wählen (meist „CP210x“ oder „USB Serial“).</li>
			<li>Nach dem Flashen den Dialog schließen und mit Schritt 2 weitermachen.</li>
		</ol>
		<esp-web-install-button manifest="firmware/kirawt32.manifest">
			<button slot="activate" class="btn haupt">Installieren / Aktualisieren</button>
			<span slot="unsupported">Nur mit Chrome oder Edge am Computer möglich.</span>
			<span slot="not-allowed">Die Seite muss über https geöffnet werden.</span>
		</esp-web-install-button>
	</section>

	<section class="karte">
		<h2><span class="nr">2</span> Panel einrichten</h2>
		<p class="leise">Verbindet sich per USB mit dem Panel und liest die aktuellen Einstellungen.</p>
		<div class="reihe">
			<button id="verbinden" class="btn haupt">Mit Panel verbinden</button>
			<button id="trennen" class="btn" hidden>Trennen</button>
			<span id="verbindung" class="badge">nicht verbunden</span>
		</div>
		<div id="geraet" class="infos" hidden></div>

		<form id="form" class="formular" hidden autocomplete="off">
			<fieldset>
				<legend>WLAN</legend>
				<label>Netzwerk (SSID)
					<div class="reihe eng"><input name="wlan_ssid" list="netze" required><button type="button" id="scan" class="btn klein">Suchen</button></div>
					<datalist id="netze"></datalist>
				</label>
				<label>Passwort <input name="wlan_passwort" type="password" placeholder="leer lassen = unverändert"></label>
			</fieldset>

			<fieldset>
				<legend>Home Assistant</legend>
				<label>Adresse <input name="ha_url" placeholder="http://192.168.1.10:8123" required></label>
				<label>Langzeit-Token <input name="ha_token" type="password" placeholder="leer lassen = unverändert"></label>
				<details class="hilfe"><summary>Wie bekomme ich den Token?</summary>
					<ol>
						<li>In Home Assistant unten links auf deinen Namen (Profil) klicken.</li>
						<li>Reiter <em>Sicherheit</em> öffnen, ganz unten <em>Token erstellen</em>.</li>
						<li>Name z. B. „WT32 Panel“, Token kopieren und hier einfügen.</li>
					</ol>
				</details>
				<label>Panel-Name <input name="panel_name" pattern="[a-z0-9_\-]+" placeholder="z. B. wohnzimmer"></label>
				<p class="leise klein">Das Layout liegt in HA unter <code>/config/www/kirawt32/<span class="panelname">panel</span>.json</code>.</p>
			</fieldset>

			<fieldset>
				<legend>Anzeige</legend>
				<label>Ausrichtung
					<select name="ausrichtung">
						<option value="0">Hochformat (USB unten)</option>
						<option value="1">Querformat</option>
						<option value="2">Hochformat gedreht</option>
						<option value="3">Querformat gedreht</option>
					</select>
				</label>
				<label>Design
					<select name="theme">
						<option value="auto">Automatisch (dunkel nach Sonnenuntergang)</option>
						<option value="hell">Hell</option>
						<option value="dunkel">Dunkel</option>
					</select>
				</label>
				<label>Helligkeit <span class="wert" data-fuer="helligkeit"></span> <input name="helligkeit" type="range" min="5" max="100"></label>
			</fieldset>

			<fieldset>
				<legend>Nachts dimmen</legend>
				<label class="schalter"><input name="nacht_aktiv" type="checkbox"> Nachtmodus aktiv</label>
				<div class="reihe eng">
					<label>von <input name="nacht_von" type="time"></label>
					<label>bis <input name="nacht_bis" type="time"></label>
				</div>
				<label>Helligkeit nachts <span class="wert" data-fuer="nacht_helligkeit"></span> <input name="nacht_helligkeit" type="range" min="0" max="100"></label>
			</fieldset>

			<fieldset>
				<legend>Bildschirmschoner</legend>
				<label>Art
					<select name="schoner_modus">
						<option value="uhr">Uhr anzeigen</option>
						<option value="dunkel">Nur abdunkeln</option>
						<option value="schwarz">Display aus</option>
						<option value="aus">Kein Bildschirmschoner</option>
					</select>
				</label>
				<label>Startet nach (Sekunden) <input name="schoner_sekunden" type="number" min="0" max="7200" step="10"></label>
				<label>Helligkeit im Schoner <span class="wert" data-fuer="schoner_helligkeit"></span> <input name="schoner_helligkeit" type="range" min="0" max="100"></label>
			</fieldset>

			<fieldset>
				<legend>Funktionen</legend>
				<label class="schalter"><input name="popups" type="checkbox"> Popups aus Home Assistant anzeigen</label>
				<label class="schalter"><input name="ota_auto" type="checkbox"> Updates automatisch über devsven.de installieren</label>
				<details class="hilfe"><summary>Erweitert</summary>
					<label>Update-Adresse <input name="ota_url"></label>
					<label>Zeitzone (POSIX) <input name="zeitzone"></label>
					<label>Layout-Pfad in HA <input name="layout_pfad"></label>
				</details>
			</fieldset>

			<div class="reihe">
				<button type="submit" class="btn haupt">Speichern</button>
				<button type="button" id="update" class="btn">Jetzt nach Update suchen</button>
				<button type="button" id="layout" class="btn">Layout neu laden</button>
				<button type="button" id="neustart" class="btn">Neustart</button>
				<button type="button" id="reset" class="btn gefahr">Werkseinstellungen</button>
			</div>
			<p id="meldung" class="meldung" role="status"></p>
		</form>
	</section>

	<section class="karte">
		<h2><span class="nr">3</span> Layout in Home Assistant anlegen</h2>
		<ol class="schritte">
			<li>In HA den Ordner <code>/config/www/kirawt32/</code> anlegen (z. B. mit dem Add-on <em>File editor</em> oder <em>Studio Code Server</em>).</li>
			<li>Darin die Datei <code><span class="panelname">panel</span>.json</code> anlegen und das Beispiel unten einfügen.</li>
			<li>Die <code>entity</code>-Werte an deine Geräte anpassen und speichern. Das Panel lädt Änderungen innerhalb von 30 Sekunden.</li>
		</ol>
		<div class="reihe">
			<button id="beispiel-kopieren" class="btn">Beispiel kopieren</button>
			<button id="beispiel-laden" class="btn">Als Datei herunterladen</button>
			<a class="btn" href="anleitung.html" target="_blank" rel="noopener">Alle Elemente &amp; Befehle</a>
		</div>
		<pre id="beispiel" class="code"></pre>
	</section>

	<section class="karte">
		<details>
			<summary><strong>Protokoll</strong> <span class="leise">(Ausgaben des Panels)</span></summary>
			<pre id="log" class="code log"></pre>
		</details>
	</section>
</main>
<footer class="fuss">Erstellt von Sven Wichmann · <a href="https://devsven.de/Content/Impressum">Impressum</a> · <a href="https://devsven.de/Content/Datenschutz">Datenschutz</a></footer>
<script src="app.js?v=<?= $v('app.js') ?>"></script>
</body>
</html>
