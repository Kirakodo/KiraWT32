<?php
/* KeyLink-Bereich „Konfigurator“: alle Einstellungen des Panels per USB (Web Serial) oder WLAN lesen und schreiben. */
require_once __DIR__ . '/_kw.php';
echo kw_kopf();
?>
<div class="kw" id="kw-konfigurator">
	<h2><i class="fas fa-sliders-h"></i> Panel einrichten</h2>
	<p class="text-muted">Verbindet sich per USB oder WLAN mit dem Panel und liest die aktuellen Einstellungen.</p>

	<div class="d-flex flex-wrap gap-2 align-items-center mb-3">
		<button type="button" class="btn btn-primary" data-kw="verbinden"><i class="fab fa-usb"></i> Per USB verbinden</button>
		<div class="input-group w-auto" data-kw="wlan-box">
			<input class="form-control" data-kw="wlan-adresse" placeholder="IP oder kirawt32-panel1.local" style="max-width:15rem">
			<button type="button" class="btn btn-outline-primary" data-kw="wlan-verbinden"><i class="fas fa-wifi"></i> Per WLAN verbinden</button>
		</div>
		<button type="button" class="btn btn-outline-secondary" data-kw="trennen" hidden>Trennen</button>
		<span class="badge text-bg-secondary" data-kw="status">nicht verbunden</span>
	</div>
	<details class="small mb-3"><summary>Wie geht WLAN?</summary>
		Das Panel muss im selben WLAN sein. Die Adresse steht nach einer USB-Verbindung oben unter „WLAN“ (z. B. <code>192.168.1.50</code>), meist geht auch <code>Panelname.local</code>.
		Beim Verbinden öffnet sich ein kleines Fenster vom Panel – das bitte offen lassen, es reicht die Daten durch (Pop-ups für diese Seite erlauben).
		Ersteinrichtung (WLAN-Daten) geht nur per USB.
	</details>
	<div class="row g-2 mb-3" data-kw="geraet" hidden></div>

	<form data-kw="form" hidden autocomplete="off" novalidate>
		<p class="small text-muted mb-2">Felder mit <span class="text-danger">*</span> müssen ausgefüllt sein.</p>
		<div class="row g-3">
			<div class="col-12"><fieldset class="border rounded p-3">
				<legend class="float-none w-auto px-1 fs-6 fw-bold">Betriebsart</legend>
				<select class="form-select mb-1" name="modus" style="max-width:26rem">
					<option value="ha">Home Assistant – Dashboard aus HA</option>
					<option value="standard">Standard – ohne HA, eigenes Design aus dem Designer</option>
				</select>
				<div class="form-text">Umschalten jederzeit möglich, ohne neu zu installieren. Das Panel startet danach neu. Im Standard-Betrieb steuern Elemente direkt Relais/GPIO, MQTT oder HTTP-Geräte.</div>
			</fieldset></div>

			<div class="col-lg-6"><fieldset class="border rounded p-3 h-100">
				<legend class="float-none w-auto px-1 fs-6 fw-bold">WLAN</legend>
				<label class="form-label">Netzwerk <span class="text-danger" title="Pflichtfeld" data-kw-nur="ha">*</span></label>
				<div class="input-group mb-2">
					<select class="form-select" data-kw="ssid-liste"><option value="">Suche Netzwerke …</option></select>
					<button type="button" class="btn btn-outline-secondary" data-kw="scan" title="Neu suchen"><i class="fas fa-sync-alt"></i></button>
				</div>
				<input class="form-control mb-2" name="wlan_ssid" placeholder="Name des versteckten Netzes" required hidden>
				<label class="form-label">Passwort</label>
				<input class="form-control" name="wlan_passwort" type="password" placeholder="leer lassen = unverändert">
			</fieldset></div>

			<div class="col-lg-6" data-kw-nur="ha"><fieldset class="border rounded p-3 h-100">
				<legend class="float-none w-auto px-1 fs-6 fw-bold">Home Assistant</legend>
				<label class="form-label">Adresse <span class="text-danger" title="Pflichtfeld">*</span></label>
				<input class="form-control mb-2" name="ha_url" placeholder="http://homeassistant.local:8123" required>
				<label class="form-label">Langzeit-Token <span class="text-danger" title="Pflichtfeld">*</span></label>
				<input class="form-control" name="ha_token" type="password" placeholder="leer lassen = unverändert">
				<details class="small mt-1"><summary>Wie bekomme ich den Token?</summary>
					In HA unten links auf deinen Namen → Reiter <em>Sicherheit</em> → ganz unten <em>Token erstellen</em> → Name z. B. „WT32 Panel“ → Token hier einfügen.
				</details>
			</fieldset></div>

			<div class="col-lg-6"><fieldset class="border rounded p-3 h-100">
				<legend class="float-none w-auto px-1 fs-6 fw-bold">Panel &amp; Dashboard</legend>
				<label class="form-label">Panel-Name <span class="text-danger" title="Pflichtfeld">*</span></label>
				<input class="form-control" name="panel_name" required pattern="[a-z0-9\-]+" placeholder="z. B. kirawt32-panel1">
				<div class="form-text mb-2">Nur a–z, 0–9 und „-“ (mindestens ein „-“, sonst nimmt HA ihn nicht als Dashboard-Adresse). Erscheint so auch im Router.</div>
				<div data-kw-nur="standard" class="small mb-2">Inhalt kommt aus dem <strong>Designer</strong> (eigene Karte) und liegt im Panel-Speicher.</div>
				<div data-kw-nur="ha">
				<label class="form-label">Inhalt</label>
				<select class="form-select mb-2" name="layout_quelle">
					<option value="dashboard">Home-Assistant-Dashboard</option>
					<option value="datei">Layout-Datei (JSON)</option>
				</select>
				<div data-kw-wenn="layout_quelle=dashboard">
					<label class="form-label">Dashboard-Pfad</label>
					<input class="form-control" name="dashboard" placeholder="leer = Panel-Name">
					<div class="form-text">Zeigt <code data-kw="dash-link">…</code></div>
				</div>
				<div data-kw-wenn="layout_quelle=datei">
					<label class="form-label">Layout-Pfad in HA</label>
					<input class="form-control" name="layout_pfad">
				</div>
				</div>
				<div class="row g-2 mt-0">
					<div class="col-6"><label class="form-label">Seitenwechsel</label>
						<select class="form-select" name="navigation"><option value="tabs">Reiter unten</option><option value="wischen">Nur wischen</option></select></div>
					<div class="col-6" data-kw-nur="ha"><label class="form-label">Spalten</label>
						<select class="form-select" name="spalten" data-zahl><option value="0">automatisch</option><option>1</option><option>2</option><option>3</option><option>4</option><option>5</option><option>6</option></select></div>
				</div>
				<div class="row g-2 mt-0" data-kw-nur="ha">
					<div class="col-6"><label class="form-label">NeonPlan 3D</label>
						<select class="form-select" name="neonplan"><option value="nativ">Grundriss 3D/2D</option><option value="liste">Kacheln</option><option value="bild">Bild (Screenshot)</option></select></div>
					<div class="col-6" data-kw-wenn="neonplan=bild"><label class="form-label">Bild neu nach Sek.</label><input class="form-control" name="neonplan_takt" type="number" min="5" max="3600"></div>
					<div class="col-12" data-kw-wenn="neonplan=bild"><label class="form-label">Bildquelle</label>
						<input class="form-control" name="neonplan_bild" placeholder="leer = Puppet-Add-on, aktuelle Ansicht">
						<div class="form-text"><code>camera.…</code>, <code>image.…</code>, <code>:10000/pfad</code> oder <code>http://…</code></div></div>
				</div>
			</fieldset></div>

			<div class="col-lg-6"><fieldset class="border rounded p-3 h-100">
				<legend class="float-none w-auto px-1 fs-6 fw-bold">Anzeige</legend>
				<div class="row g-2 mb-2">
					<div class="col-6"><label class="form-label">Ausrichtung</label>
						<select class="form-select" name="ausrichtung" data-zahl>
							<option value="0">Hochformat</option><option value="1">Querformat</option>
							<option value="2">Hochformat gedreht</option><option value="3">Querformat gedreht</option>
						</select></div>
					<div class="col-6"><label class="form-label">Design</label>
						<select class="form-select" name="theme">
							<option value="auto">Automatisch</option><option value="hell">Hell</option><option value="dunkel">Dunkel</option>
						</select></div>
				</div>
				<label class="form-label">Helligkeit <output data-fuer="helligkeit"></output></label>
				<input class="form-range" name="helligkeit" type="range" min="5" max="100">
			</fieldset></div>

			<div class="col-lg-6"><fieldset class="border rounded p-3 h-100">
				<legend class="float-none w-auto px-1 fs-6 fw-bold">Nachts dimmen</legend>
				<div class="form-check form-switch mb-2"><input class="form-check-input" name="nacht_aktiv" type="checkbox" id="kw-nacht"><label class="form-check-label" for="kw-nacht">aktiv</label></div>
				<div data-kw-wenn="nacht_aktiv">
					<div class="row g-2 mb-2">
						<div class="col-6"><label class="form-label">von</label><input class="form-control" name="nacht_von" type="time"></div>
						<div class="col-6"><label class="form-label">bis</label><input class="form-control" name="nacht_bis" type="time"></div>
					</div>
					<label class="form-label">Helligkeit nachts <output data-fuer="nacht_helligkeit"></output></label>
					<input class="form-range" name="nacht_helligkeit" type="range" min="0" max="100">
				</div>
			</fieldset></div>

			<div class="col-lg-6"><fieldset class="border rounded p-3 h-100">
				<legend class="float-none w-auto px-1 fs-6 fw-bold">Bildschirmschoner</legend>
				<div class="form-check form-switch mb-2"><input class="form-check-input" name="schoner_aktiv" type="checkbox" id="kw-schoner"><label class="form-check-label" for="kw-schoner">aktiv</label></div>
				<div data-kw-wenn="schoner_aktiv">
					<div class="row g-2 mb-2">
						<div class="col-6"><label class="form-label">Art</label>
							<select class="form-select" name="schoner_modus">
								<option value="uhr">Uhr</option><option value="haus">Springendes Haus</option><option value="dunkel">Abdunkeln</option><option value="schwarz">Display aus</option>
							</select></div>
						<div class="col-6"><label class="form-label">nach Sekunden</label><input class="form-control" name="schoner_sekunden" type="number" min="0" max="7200"></div>
					</div>
					<label class="form-label">Helligkeit im Schoner <output data-fuer="schoner_helligkeit"></output></label>
					<input class="form-range" name="schoner_helligkeit" type="range" min="0" max="100">
				</div>
			</fieldset></div>

			<div class="col-lg-6"><fieldset class="border rounded p-3 h-100">
				<legend class="float-none w-auto px-1 fs-6 fw-bold">Sperre &amp; Startseite</legend>
				<label class="form-label">PIN</label>
				<input class="form-control" name="pin" inputmode="numeric" pattern="[0-9]{0,8}" placeholder="leer = keine Sperre">
				<div class="row g-2 mt-0">
					<div class="col-6"><label class="form-label">Sperren nach Sek.</label><input class="form-control" name="sperre_sekunden" type="number" min="0" max="7200"></div>
					<div class="col-6"><label class="form-label">Zur Startseite nach Sek.</label><input class="form-control" name="startseite_nach" type="number" min="0" max="7200"></div>
				</div>
				<div class="form-text">0 = aus. Sperren auch per HA möglich (siehe Layout).</div>
			</fieldset></div>

			<div class="col-lg-6"><fieldset class="border rounded p-3 h-100">
				<legend class="float-none w-auto px-1 fs-6 fw-bold">Funktionen</legend>
				<div class="form-check form-switch"><input class="form-check-input" name="popups" type="checkbox" id="kw-popups"><label class="form-check-label" for="kw-popups">Popups anzeigen (aus HA oder per MQTT-Befehl)</label></div>
				<div class="form-check form-switch"><input class="form-check-input" name="wlan_zugriff" type="checkbox" id="kw-wlanzugriff"><label class="form-check-label" for="kw-wlanzugriff">Zugriff per WLAN (Konfigurator, Designer, Updates)</label></div>
				<div class="mb-2 ms-4" data-kw-wenn="wlan_zugriff">
					<input class="form-control form-control-sm" name="wlan_kennwort" type="password" placeholder="optionales WLAN-Kennwort" style="max-width:16rem">
					<div class="form-text">Leer = ohne Kennwort (nur im eigenen WLAN erreichbar). Feld leer lassen = unverändert.</div>
				</div>
				<div class="form-check form-switch mb-2"><input class="form-check-input" name="ota_auto" type="checkbox" id="kw-ota"><label class="form-check-label" for="kw-ota">Updates automatisch installieren</label></div>
				<div class="row g-2 mb-2" data-kw-wenn="ota_auto">
					<div class="col-6"><label class="form-label">Nach Updates suchen</label>
						<select class="form-select" name="update_stunden" data-zahl>
							<option value="1">jede Stunde</option><option value="3">alle 3 Stunden</option><option value="6">alle 6 Stunden</option>
							<option value="12">alle 12 Stunden</option><option value="24">einmal am Tag</option><option value="168">einmal pro Woche</option>
						</select></div>
				</div>
				<div class="border rounded p-2 small mb-2">
					<div>Installiert: <strong data-kw="upd-inst">–</strong> · Neueste: <strong data-kw="upd-neu">–</strong></div>
					<div class="my-1" data-kw="upd-text"></div>
					<div class="d-flex flex-wrap gap-2">
						<button type="button" class="btn btn-sm btn-outline-secondary" data-kw="update-pruefen"><i class="fas fa-sync-alt"></i> Jetzt prüfen</button>
						<button type="button" class="btn btn-sm btn-success" data-kw="update-jetzt" hidden><i class="fas fa-download"></i> Jetzt updaten</button>
					</div>
				</div>
				<details class="small"><summary>Erweitert</summary>
					<label class="form-label mt-2">Update-Quelle</label><input class="form-control mb-2" name="ota_url">
					<label class="form-label">Zeitzone (POSIX)</label><input class="form-control" name="zeitzone">
				</details>
			</fieldset></div>

			<div class="col-lg-6"><fieldset class="border rounded p-3 h-100">
				<legend class="float-none w-auto px-1 fs-6 fw-bold">MQTT</legend>
				<div class="form-check form-switch mb-2"><input class="form-check-input" name="mqtt_aktiv" type="checkbox" id="kw-mqtt"><label class="form-check-label" for="kw-mqtt">aktiv <span data-kw-nur="ha">(Panel erscheint als Gerät in HA)</span><span data-kw-nur="standard">(für Designer-Elemente und Befehle über <code>&lt;Panel&gt;/befehl</code>)</span></label></div>
				<div data-kw-wenn="mqtt_aktiv">
					<div class="row g-2 mb-2">
						<div class="col-8"><label class="form-label">Broker</label><input class="form-control" name="mqtt_host" placeholder="homeassistant.local"></div>
						<div class="col-4"><label class="form-label">Port</label><input class="form-control" name="mqtt_port" type="number" min="1" max="65535"></div>
					</div>
					<div class="row g-2">
						<div class="col-6"><label class="form-label">Benutzer</label><input class="form-control" name="mqtt_benutzer"></div>
						<div class="col-6"><label class="form-label">Passwort</label><input class="form-control" name="mqtt_passwort" type="password" placeholder="leer = unverändert"></div>
					</div>
					<details class="small mt-2"><summary>Wo finde ich das in Home Assistant?</summary>
						<ol class="mt-2 mb-1 ps-3">
							<li><strong>Broker installieren</strong> (falls noch nicht): <em>Einstellungen → Add-ons → Add-on-Store → „Mosquitto broker“ → Installieren → Starten</em>. „Beim Start starten“ einschalten.</li>
							<li><strong>MQTT-Integration</strong>: <em>Einstellungen → Geräte &amp; Dienste</em>. „MQTT“ erscheint meist als „Entdeckt“ → <em>Konfigurieren</em>.</li>
							<li><strong>Benutzer für das Panel</strong>: <em>Einstellungen → Personen → Benutzer → Benutzer hinzufügen</em> (oben „Erweiterter Modus“ im Profil einschalten, falls der Reiter fehlt). Name z. B. <code>mqtt-panel</code>, Passwort merken, „Darf sich anmelden“ ist egal. Diesen Benutzernamen und das Passwort hier eintragen.</li>
							<li><strong>Broker</strong> = Adresse deines Home Assistant ohne <code>http://</code> und ohne <code>:8123</code>, z. B. <code>homeassistant.local</code> oder <code>192.168.1.10</code>.</li>
							<li><strong>Port</strong> = <code>1883</code> (Standard des Mosquitto-Add-ons).</li>
						</ol>
						Nach dem Speichern erscheint das Panel unter <em>Einstellungen → Geräte &amp; Dienste → MQTT → Geräte</em>.
					</details>
				</div>
			</fieldset></div>

			<div class="col-lg-6"><fieldset class="border rounded p-3 h-100">
				<legend class="float-none w-auto px-1 fs-6 fw-bold">Anschlüsse (GPIO)</legend>
				<div class="table-responsive">
					<table class="table table-sm align-middle mb-1">
						<thead><tr><th>Pin</th><th>Funktion</th><th>Name</th><th title="Signal umkehren">Inv.</th></tr></thead>
						<tbody data-kw="gpio"></tbody>
					</table>
				</div>
				<div class="form-text" data-kw-nur="ha">Eingänge lösen in HA das Ereignis <code>kirawt32_eingang</code> aus, mit MQTT auch eigene Entitäten.</div>
				<div class="form-text" data-kw-nur="standard">Hier eingerichtete Ausgänge (Relais) und Eingänge kannst du im Designer mit Tasten, Schaltern und Anzeigen verbinden.</div>
			</fieldset></div>
		</div>

		<div class="d-flex flex-wrap gap-2 mt-3">
			<button type="submit" class="btn btn-success"><i class="fas fa-save"></i> Speichern</button>
			<button type="button" class="btn btn-outline-secondary" data-kw="layout">Inhalt neu laden</button>
			<button type="button" class="btn btn-outline-secondary" data-kw="neustart">Neustart</button>
			<button type="button" class="btn btn-outline-secondary" data-kw="backup"><i class="fas fa-file-download"></i> Backup speichern</button>
			<button type="button" class="btn btn-outline-secondary" data-kw="restore"><i class="fas fa-file-upload"></i> Backup einspielen</button>
			<input type="file" accept=".json,application/json" data-kw="backup-datei" hidden>
			<button type="button" class="btn btn-outline-danger" data-kw="reset">Werkseinstellungen</button>
		</div>
		<p class="mt-2 mb-0 fw-semibold" data-kw="meldung" role="status"></p>
	</form>

	<details class="mt-3"><summary>Protokoll (Ausgaben des Panels)</summary><pre class="kw-code" data-kw="log"></pre></details>
</div>
