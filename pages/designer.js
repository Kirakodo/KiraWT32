/* KiraWT32 – Designer für den Standard-Betrieb (ohne Home Assistant).
   Elemente frei auf dem Display platzieren, Aktionen (GPIO/Relais, MQTT, HTTP, Seite, Panel-Befehl) und
   Datenquellen (MQTT, GPIO) zuweisen, per USB oder WLAN aufs Panel übertragen (/layout.json + Bilder).
   Braucht kirawt32.js (Verbindung: window.kwSeriell). Die ganze Oberfläche entsteht hier, Designer.php ist nur die Hülle. */
(() => {
	'use strict';
	const box = document.getElementById('kw-designer');
	if (!box || box.dataset.fertig) return;
	box.dataset.fertig = '1';

	const esc = (s) => String(s ?? '').replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
	const S = () => window.kwSeriell;
	const RASTER = 4, KOPF = 32, REITER = 46;
	const SPEICHER = 'kw-designer-entwurf';
	const FARBEN = { bg: '#0F1115', card: '#1C2029', text: '#E8EAED', dim: '#8A919C', accent: '#F5A623' };
	const PINS = [2, 4, 5, 25, 26, 27, 32, 33, 34, 35, 36];

	const ICONS = {
		licht: 'lightbulb', power: 'power-off', temperatur: 'thermometer-half', wasser: 'tint', sonne: 'sun', mond: 'moon',
		wolke: 'cloud', regen: 'cloud-rain', schnee: 'snowflake', blitz: 'bolt', wind: 'wind', haus: 'home', feuer: 'fire',
		hoch: 'chevron-up', runter: 'chevron-down', links: 'chevron-left', rechts: 'chevron-right', stopp: 'stop', play: 'play',
		pause: 'pause', weiter: 'step-forward', zurueck: 'step-backward', lautstaerke: 'volume-up', schloss: 'lock', offen: 'unlock',
		schild: 'shield-alt', kamera: 'camera', plus: 'plus', minus: 'minus', ok: 'check', x: 'times', zahnrad: 'cog', wlan: 'wifi',
		warnung: 'exclamation-triangle', glocke: 'bell', luefter: 'fan', stecker: 'plug', menue: 'bars', info: 'info-circle', szene: 'magic'
	};

	// ---------------- Element-Typen ----------------
	const TYPEN = {
		d_text: { name: 'Text', icon: 'font', b: 200, h: 40, neu: { text: 'Text', schrift: 20 } },
		d_taste: { name: 'Taste', icon: 'hand-pointer', b: 140, h: 80, neu: { text: 'Taste', icon: 'power', aktion: { typ: 'keine' } } },
		d_schalter: { name: 'Schalter', icon: 'toggle-on', b: 140, h: 100, neu: { text: 'Licht', icon: 'licht', aktion: { typ: 'gpio', pin: 25 } } },
		d_regler: { name: 'Regler', icon: 'sliders-h', b: 280, h: 70, neu: { text: 'Helligkeit', einheit: ' %', min: 0, max: 100, aktion: { typ: 'keine' } } },
		d_wert: { name: 'Wert', icon: 'tachometer-alt', b: 140, h: 90, neu: { titel: 'Temperatur', einheit: ' °C', dezimal: 1, quelle: { typ: 'mqtt', topic: '' } } },
		d_balken: { name: 'Balken', icon: 'battery-half', b: 200, h: 50, neu: { min: 0, max: 100, einheit: ' %', quelle: { typ: 'mqtt', topic: '' } } },
		d_uhr: { name: 'Uhr', icon: 'clock', b: 240, h: 90, neu: { format: 'uhr', schrift: 64 } },
		d_flaeche: { name: 'Fläche', icon: 'square', b: 200, h: 100, neu: { farbe: '#1C2029', radius: 12 } },
		d_bild: { name: 'Bild', icon: 'image', b: 160, h: 120, neu: { radius: 8 } },
		d_seite: { name: 'Seitenwechsel', icon: 'arrow-right', b: 140, h: 60, neu: { text: 'Weiter', icon: 'rechts', ziel: 1 } }
	};

	// ---------------- Vorlagen ----------------
	const VORLAGEN = [
		{ name: 'Relais-Schalter (GPIO 25)', el: [{ typ: 'd_schalter', b: 140, h: 100, text: 'Relais 1', icon: 'stecker', aktion: { typ: 'gpio', pin: 25 } }] },
		{ name: 'Licht dimmen (PWM GPIO 26)', el: [{ typ: 'd_regler', b: 288, h: 70, text: 'Licht', einheit: ' %', min: 0, max: 100, aktion: { typ: 'gpio', pin: 26 } }] },
		{ name: 'Temperatur (MQTT)', el: [{ typ: 'd_wert', b: 140, h: 90, titel: 'Temperatur', einheit: ' °C', dezimal: 1, farbe: '#1C2029', radius: 12, quelle: { typ: 'mqtt', topic: 'sensor/wohnzimmer/temperatur' } }] },
		{ name: 'Tasmota-Steckdose (HTTP)', el: [{ typ: 'd_schalter', b: 140, h: 100, text: 'Steckdose', icon: 'stecker', aktion: { typ: 'http', methode: 'GET', url_an: 'http://192.168.1.60/cm?cmnd=Power%20On', url_aus: 'http://192.168.1.60/cm?cmnd=Power%20Off' } }] },
		{ name: 'Shelly-Relais (HTTP)', el: [{ typ: 'd_schalter', b: 140, h: 100, text: 'Shelly', icon: 'licht', aktion: { typ: 'http', methode: 'GET', url_an: 'http://192.168.1.61/relay/0?turn=on', url_aus: 'http://192.168.1.61/relay/0?turn=off' } }] },
		{ name: 'Tasmota per MQTT', el: [{ typ: 'd_schalter', b: 140, h: 100, text: 'Tasmota', icon: 'stecker', aktion: { typ: 'mqtt', topic: 'cmnd/tasmota_1/POWER', payload_an: 'ON', payload_aus: 'OFF' }, quelle: { typ: 'mqtt', topic: 'stat/tasmota_1/POWER' } }] },
		{ name: 'Rollladen hoch/stopp/runter', el: [
			{ typ: 'd_taste', x: 0, b: 92, h: 70, icon: 'hoch', aktion: { typ: 'mqtt', topic: 'rollladen/wohnzimmer/set', payload: 'OPEN' } },
			{ typ: 'd_taste', x: 100, b: 92, h: 70, icon: 'stopp', aktion: { typ: 'mqtt', topic: 'rollladen/wohnzimmer/set', payload: 'STOP' } },
			{ typ: 'd_taste', x: 200, b: 92, h: 70, icon: 'runter', aktion: { typ: 'mqtt', topic: 'rollladen/wohnzimmer/set', payload: 'CLOSE' } }] },
		{ name: 'Tür-Kontakt (Eingang GPIO 34)', el: [{ typ: 'd_wert', b: 140, h: 90, titel: 'Haustür', format: '{wert}', farbe: '#1C2029', radius: 12, quelle: { typ: 'gpio', pin: 34 } }] },
		{ name: 'Uhr mit Datum', el: [{ typ: 'd_uhr', b: 300, h: 110, format: 'beides', schrift: 28 }] },
		{ name: 'Display-Helligkeit', el: [{ typ: 'd_regler', b: 288, h: 70, text: 'Display', einheit: ' %', min: 5, max: 100, aktion: { typ: 'befehl', befehl: { aktion: 'helligkeit' } } }] },
		{ name: 'Seiten-Navigation (unten)', el: [
			{ typ: 'd_seite', x: 0, b: 150, h: 50, text: 'Zurück', icon: 'links', ziel: 0 },
			{ typ: 'd_seite', x: 160, b: 150, h: 50, text: 'Weiter', icon: 'rechts', ziel: 1 }] },
		{ name: 'Titelleiste', el: [
			{ typ: 'd_flaeche', x: 0, b: 320, h: 48, farbe: '#F5A623', radius: 0 },
			{ typ: 'd_text', x: 0, b: 320, h: 48, text: 'Mein Panel', schrift: 28, textfarbe: '#0F1115' }] }
	];
	const SEITEN_VORLAGEN = [
		{ name: 'Start: Uhr + 4 Schalter', seite: (W, H) => ({ titel: 'Start', elemente: [
			{ typ: 'd_uhr', x: 0, y: 8, b: W, h: 110, format: 'beides', schrift: 28 },
			...[0, 1, 2, 3].map((i) => ({ typ: 'd_schalter', x: 8 + (i % 2) * ((W - 24) / 2 + 8), y: 128 + Math.floor(i / 2) * 120, b: (W - 24) / 2, h: 110, text: 'Relais ' + (i + 1), icon: 'stecker', aktion: { typ: 'gpio', pin: [25, 26, 27, 32][i] } }))] }) },
		{ name: 'Steuerung: 6 Tasten', seite: (W) => ({ titel: 'Steuerung', elemente: [0, 1, 2, 3, 4, 5].map((i) => ({
			typ: 'd_taste', x: 8 + (i % 2) * ((W - 24) / 2 + 8), y: 8 + Math.floor(i / 2) * 104, b: (W - 24) / 2, h: 96, text: 'Taste ' + (i + 1), icon: 'power', aktion: { typ: 'mqtt', topic: 'panel/taste' + (i + 1), payload: '1' } })) }) },
		{ name: 'Klima: Werte + Balken', seite: (W) => ({ titel: 'Klima', elemente: [
			{ typ: 'd_wert', x: 8, y: 8, b: (W - 24) / 2, h: 100, titel: 'Temperatur', einheit: ' °C', dezimal: 1, farbe: '#1C2029', radius: 12, quelle: { typ: 'mqtt', topic: 'sensor/temperatur' } },
			{ typ: 'd_wert', x: (W - 24) / 2 + 16, y: 8, b: (W - 24) / 2, h: 100, titel: 'Feuchte', einheit: ' %', dezimal: 0, farbe: '#1C2029', radius: 12, quelle: { typ: 'mqtt', topic: 'sensor/feuchte' } },
			{ typ: 'd_balken', x: 8, y: 120, b: W - 16, h: 50, einheit: ' %', quelle: { typ: 'mqtt', topic: 'sensor/feuchte' } }] }) }
	];

	// ---------------- Zustand ----------------
	const leer = () => ({ format: 1, frei: true, kopfzeile: true, navigation: 'tabs', ausrichtung: 'hoch', seiten: [{ titel: 'Start', hintergrund: '', elemente: [] }], bilder: {} });
	let D = leer(), seite = 0, auswahl = null, zoom = 1;
	try { const g = JSON.parse(localStorage.getItem(SPEICHER)); if (g && g.seiten) D = Object.assign(leer(), g); } catch {}
	let speicherUhr = 0;
	const merken = () => {
		clearTimeout(speicherUhr);
		speicherUhr = setTimeout(() => {
			try { localStorage.setItem(SPEICHER, JSON.stringify(D)); }
			catch { meld('Entwurf zu groß für den Browser-Speicher (Bilder?). Bitte „Exportieren“ zum Sichern nutzen.', 'fehler'); }
		}, 400);
	};
	const W = () => (D.ausrichtung === 'quer' ? 480 : 320);
	const nutzH = () => (D.ausrichtung === 'quer' ? 320 : 480) - (D.kopfzeile ? KOPF : 0) - (D.navigation !== 'wischen' && D.seiten.length > 1 ? REITER : 0);
	const snap = (v) => Math.round(v / RASTER) * RASTER;
	const P = () => D.seiten[seite];

	// ---------------- Grundgerüst ----------------
	box.innerHTML = `
	<h2><i class="fas fa-pencil-ruler"></i> Designer <small class="text-muted fs-6">für die Standard-Firmware (ohne HA)</small></h2>
	<p class="text-muted small">Elemente links anklicken oder eine Vorlage wählen, auf dem Display verschieben (ziehen) und an der Ecke unten rechts in der Größe ändern. Rechts stellst du Text, Farben und die Aktion ein. Der Entwurf wird im Browser gespeichert.</p>
	<div class="d-flex flex-wrap gap-2 align-items-center mb-2">
		<button type="button" class="btn btn-primary btn-sm" data-d="usb"><i class="fab fa-usb"></i> Per USB verbinden</button>
		<div class="input-group input-group-sm w-auto" data-d="wlan-box">
			<input class="form-control" data-d="adresse" placeholder="IP oder Panelname.local" style="max-width:13rem">
			<button type="button" class="btn btn-outline-primary" data-d="wlan"><i class="fas fa-wifi"></i> Per WLAN</button>
		</div>
		<button type="button" class="btn btn-outline-secondary btn-sm" data-d="trennen" hidden>Trennen</button>
		<span class="badge text-bg-secondary" data-d="status">nicht verbunden</span>
		<span class="vr mx-1"></span>
		<button type="button" class="btn btn-success btn-sm" data-d="senden"><i class="fas fa-upload"></i> Aufs Panel übertragen</button>
		<button type="button" class="btn btn-outline-secondary btn-sm" data-d="laden"><i class="fas fa-download"></i> Vom Panel laden</button>
	</div>
	<div class="d-flex flex-wrap gap-2 align-items-center mb-3 small">
		<select class="form-select form-select-sm w-auto" data-d="ausrichtung"><option value="hoch">Hochformat 320×480</option><option value="quer">Querformat 480×320</option></select>
		<div class="form-check form-switch m-0"><input class="form-check-input" type="checkbox" data-d="kopfzeile" id="kwd-kopf"><label class="form-check-label" for="kwd-kopf">Kopfzeile (Titel, Uhr, Status)</label></div>
		<select class="form-select form-select-sm w-auto" data-d="navigation" title="Seitenwechsel"><option value="tabs">Reiter unten</option><option value="wischen">Nur wischen</option></select>
		<span class="vr mx-1"></span>
		<button type="button" class="btn btn-outline-secondary btn-sm" data-d="export"><i class="fas fa-file-export"></i> Exportieren</button>
		<button type="button" class="btn btn-outline-secondary btn-sm" data-d="import"><i class="fas fa-file-import"></i> Importieren</button>
		<input type="file" accept=".json,application/json" data-d="import-datei" hidden>
		<button type="button" class="btn btn-outline-danger btn-sm" data-d="neu">Alles neu</button>
	</div>
	<div class="row g-3">
		<div class="col-lg-3 col-md-4">
			<div class="fw-semibold small mb-1">Elemente</div>
			<div class="d-grid gap-1 mb-3" data-d="palette" style="grid-template-columns:1fr 1fr"></div>
			<div class="fw-semibold small mb-1">Vorlagen</div>
			<select class="form-select form-select-sm mb-1" data-d="vorlage"><option value="">Vorlage einfügen …</option></select>
			<select class="form-select form-select-sm mb-3" data-d="seitenvorlage"><option value="">Ganze Seite als Vorlage …</option></select>
			<div class="fw-semibold small mb-1">Bild einfügen</div>
			<input type="file" accept="image/*" class="form-control form-control-sm mb-3" data-d="bild-datei">
		</div>
		<div class="col-lg-5 col-md-8">
			<div class="d-flex flex-wrap gap-1 mb-2 align-items-center" data-d="seiten"></div>
			<div class="d-flex gap-2 align-items-center mb-2 small">
				<label>Hintergrund <input type="color" data-d="hintergrund" class="form-control form-control-color form-control-sm d-inline-block align-middle" style="width:2.2rem"></label>
				<button type="button" class="btn btn-link btn-sm p-0" data-d="hintergrund-weg">Standard</button>
				<span class="ms-auto text-muted" data-d="pos"></span>
			</div>
			<div data-d="buehne" style="overflow:auto;max-width:100%"><div data-d="geraet" style="position:relative;border:10px solid #222;border-radius:14px;box-sizing:content-box;background:${FARBEN.bg};font-family:system-ui,sans-serif;user-select:none;touch-action:none"></div></div>
		</div>
		<div class="col-lg-4">
			<div data-d="eigenschaften"><p class="text-muted small">Kein Element gewählt. Klicke ein Element auf dem Display an.</p></div>
		</div>
	</div>
	<p class="mt-2 mb-0 fw-semibold" data-d="meldung" role="status"></p>
	<details class="mt-2 small"><summary>Tipps</summary>
		<ul class="mt-2">
			<li>Pfeiltasten verschieben das gewählte Element um 1 px (mit Umschalt um 8 px), <kbd>Entf</kbd> löscht, <kbd>Strg</kbd>+<kbd>D</kbd> verdoppelt.</li>
			<li>Relais und Eingänge zuerst im Konfigurator unter <em>Anschlüsse (GPIO)</em> einrichten, dann hier per Aktion „GPIO“ verwenden.</li>
			<li>MQTT-Aktionen und -Quellen brauchen im Konfigurator einen MQTT-Broker. In Texten und Nachrichten wird <code>{wert}</code> durch den aktuellen Wert ersetzt.</li>
			<li>HTTP-Aktionen rufen Geräte im Heimnetz direkt auf, z. B. Tasmota (<code>/cm?cmnd=Power%20On</code>) oder Shelly (<code>/relay/0?turn=on</code>).</li>
		</ul>
	</details>`;
	const $ = (n) => box.querySelector(`[data-d="${n}"]`);
	const geraet = $('geraet');
	const meld = (t, art = '') => { const m = $('meldung'); m.textContent = t; m.className = 'mt-2 mb-0 fw-semibold' + (art === 'ok' ? ' text-success' : art === 'fehler' ? ' text-danger' : ''); };

	$('palette').innerHTML = Object.entries(TYPEN).map(([t, d]) => `<button type="button" class="btn btn-outline-secondary btn-sm text-start" data-typ="${t}"><i class="fas fa-${d.icon} fa-fw"></i> ${d.name}</button>`).join('');
	$('palette').style.display = 'grid';
	$('vorlage').insertAdjacentHTML('beforeend', VORLAGEN.map((v, i) => `<option value="${i}">${esc(v.name)}</option>`).join(''));
	$('seitenvorlage').insertAdjacentHTML('beforeend', SEITEN_VORLAGEN.map((v, i) => `<option value="${i}">${esc(v.name)}</option>`).join(''));

	// ---------------- Anzeige ----------------
	const farbe = (v, def) => (v && /^#[0-9a-f]{6}$/i.test(v) ? v : def);
	const iconHtml = (n, gr) => (ICONS[n] ? `<i class="fas fa-${ICONS[n]}" style="font-size:${gr}px"></i>` : '');
	function inhalt(e) {
		const tf = farbe(e.textfarbe, FARBEN.text), sch = e.schrift || 20;
		const al = e.ausrichtung === 'links' ? 'left;padding-left:4px' : e.ausrichtung === 'rechts' ? 'right;padding-right:4px' : 'center';
		const mitte = (html, gr = sch) => `<div style="display:flex;align-items:center;width:100%;height:100%;color:${tf};font-size:${gr}px;line-height:1.15;overflow:hidden"><div style="width:100%;box-sizing:border-box;text-align:${al};white-space:pre-wrap">${html}</div></div>`;
		switch (e.typ) {
			case 'd_text': return mitte(esc(e.text || ''));
			case 'd_taste': case 'd_seite': case 'd_schalter': {
				const ic = iconHtml(e.icon, e.h >= 110 ? 48 : 26), t = esc(e.text || '');
				if (ic && t && e.h >= 70) return `<div style="display:flex;flex-direction:column;align-items:center;justify-content:center;gap:6px;height:100%;color:${tf}">${ic}<span style="font-size:14px">${t}</span></div>`;
				return mitte((ic ? ic + (t ? '&nbsp; ' : '') : '') + t, e.schrift || 20);
			}
			case 'd_regler': {
				const vert = e.h > e.b;
				const ak = farbe(e.farbe_an, FARBEN.accent);
				return `<div style="position:relative;height:100%;color:${tf};font-size:14px">${e.text && !vert ? `<div style="text-align:center;padding-top:2px">${esc(e.text)} 50${esc(e.einheit || '')}</div>` : ''}
					<div style="position:absolute;${vert ? 'left:50%;top:12px;bottom:12px;width:14px;transform:translateX(-50%)' : 'left:14px;right:14px;bottom:' + Math.max(8, (e.h - (e.text ? 22 : 0)) / 2 - 7) + 'px;height:14px'};background:#3a3f4b;border-radius:8px">
					<div style="position:absolute;${vert ? 'bottom:0;left:0;right:0;height:50%' : 'left:0;top:0;bottom:0;width:50%'};background:${ak};border-radius:8px"></div></div></div>`;
			}
			case 'd_wert': return `<div style="height:100%;display:flex;flex-direction:column;justify-content:center;align-items:center;color:${tf}">${e.titel ? `<div style="font-size:14px;color:${farbe(e.titelfarbe, FARBEN.dim)}">${esc(e.titel)}</div>` : ''}<div style="font-size:${e.schrift || 28}px">${esc((e.format || '{wert}' + (e.einheit || '')).replace('{wert}', '21.5'))}</div></div>`;
			case 'd_balken': {
				const vert = e.h > e.w, ak = farbe(e.farbe_an, FARBEN.accent);
				return `<div style="position:relative;height:100%;color:${tf};font-size:14px"><div style="position:absolute;${vert ? 'bottom:2px' : 'top:2px'};left:0;right:0;text-align:center">60${esc(e.einheit || '')}</div>
					<div style="position:absolute;left:4px;right:4px;${vert ? 'top:4px;bottom:22px' : 'bottom:4px;top:22px'};background:#3a3f4b;border-radius:6px;overflow:hidden"><div style="position:absolute;left:0;bottom:0;${vert ? 'right:0;height:60%' : 'top:0;width:60%'};background:${ak}"></div></div></div>`;
			}
			case 'd_uhr': return mitte(e.format === 'datum' ? 'Samstag, 28.11.2026' : e.format === 'sekunden' ? '12:34:56' : e.format === 'beides' ? '12:34<br><span style="font-size:14px">Samstag, 28.11.</span>' : '12:34', sch);
			case 'd_bild': return e.datei && D.bilder[e.datei] ? `<img src="${D.bilder[e.datei]}" style="width:100%;height:100%;object-fit:contain;pointer-events:none">` : mitte('<i class="fas fa-image"></i> kein Bild', 14);
			default: return '';
		}
	}
	function stil(e) {
		const knopf = ['d_taste', 'd_seite', 'd_schalter'].includes(e.typ);
		let bg = e.farbe ? farbe(e.farbe, 'transparent') : knopf ? FARBEN.card : e.typ === 'd_flaeche' ? FARBEN.card : 'transparent';
		if (e.typ === 'd_schalter' && e._an) bg = farbe(e.farbe_an, FARBEN.accent);
		const rad = e.radius ?? (knopf && !e.farbe ? 12 : 0);
		const op = e.farbe && e.deckkraft != null ? e.deckkraft / 255 : 1;
		return `left:${e.x}px;top:${e.y}px;width:${e.b}px;height:${e.h}px;border-radius:${rad}px;` +
			(e.rahmen ? `border:${e.rahmen}px solid ${farbe(e.rahmenfarbe, FARBEN.dim)};` : '') +
			`background:${bg === 'transparent' ? 'transparent' : bg};${op < 1 ? 'background:' + hexA(bg, op) + ';' : ''}box-sizing:border-box;overflow:hidden;`;
	}
	const hexA = (h, a) => { if (!/^#/.test(h)) return h; const n = parseInt(h.slice(1), 16); return `rgba(${n >> 16},${(n >> 8) & 255},${n & 255},${a})`; };

	function zeichnen() {
		const w = W(), h = (D.ausrichtung === 'quer' ? 320 : 480);
		const nh = nutzH(), reiter = D.navigation !== 'wischen' && D.seiten.length > 1;
		geraet.style.width = w + 'px';
		geraet.style.height = h + 'px';
		const bg = farbe(P().hintergrund, FARBEN.bg);
		let html = '';
		if (D.kopfzeile) html += `<div style="position:absolute;left:0;top:0;width:${w}px;height:${KOPF}px;box-sizing:border-box;background:${FARBEN.bg};color:${FARBEN.text};display:flex;align-items:center;padding:0 10px;font-size:16px;justify-content:space-between;z-index:3"><span>${esc(P().titel)}</span><span>12:34</span><span style="font-size:12px;color:${FARBEN.dim}"><i class="fas fa-wifi"></i></span></div>`;
		html += `<div data-flaeche style="position:absolute;left:0;top:${D.kopfzeile ? KOPF : 0}px;width:${w}px;height:${nh}px;background:${bg};overflow:hidden;background-image:linear-gradient(rgba(255,255,255,.04) 1px,transparent 1px),linear-gradient(90deg,rgba(255,255,255,.04) 1px,transparent 1px);background-size:16px 16px">`;
		P().elemente.forEach((e, i) => {
			const sel = auswahl === i;
			html += `<div data-i="${i}" style="position:absolute;${stil(e)}${sel ? 'outline:2px solid #3E8EED;outline-offset:1px;z-index:2;' : ''}cursor:move">${inhalt(e)}${sel ? '<div data-griff style="position:absolute;right:0;bottom:0;width:14px;height:14px;background:#3E8EED;cursor:nwse-resize;border-top-left-radius:4px"></div>' : ''}</div>`;
		});
		html += '</div>';
		if (reiter) html += `<div style="position:absolute;left:0;bottom:0;width:${w}px;height:${REITER}px;background:${FARBEN.card};display:flex;z-index:3">${D.seiten.map((s, i) => `<div style="flex:1;display:flex;align-items:center;justify-content:center;font-size:14px;color:${i === seite ? FARBEN.accent : FARBEN.dim};${i === seite ? 'border-top:3px solid ' + FARBEN.accent : ''}">${esc(s.titel)}</div>`).join('')}</div>`;
		geraet.innerHTML = html;
		// Seiten-Reiter im Designer
		$('seiten').innerHTML = D.seiten.map((s, i) => `<button type="button" class="btn btn-sm ${i === seite ? 'btn-primary' : 'btn-outline-secondary'}" data-seite="${i}">${esc(s.titel)}</button>`).join('') +
			'<button type="button" class="btn btn-sm btn-outline-success" data-seite-neu title="Seite hinzufügen"><i class="fas fa-plus"></i> Seite</button>' +
			'<button type="button" class="btn btn-sm btn-outline-secondary" data-seite-name title="Seite umbenennen"><i class="fas fa-i-cursor"></i></button>' +
			(D.seiten.length > 1 ? '<button type="button" class="btn btn-sm btn-outline-secondary" data-seite-links title="Seite nach links"><i class="fas fa-arrow-left"></i></button><button type="button" class="btn btn-sm btn-outline-danger" data-seite-weg title="Seite löschen"><i class="fas fa-trash"></i></button>' : '');
		$('hintergrund').value = farbe(P().hintergrund, FARBEN.bg);
		$('ausrichtung').value = D.ausrichtung;
		$('kopfzeile').checked = !!D.kopfzeile;
		$('navigation').value = D.navigation;
		const e = P().elemente[auswahl];
		$('pos').textContent = e ? `x ${e.x}  y ${e.y}  ·  ${e.b} × ${e.h}` : `Fläche ${w} × ${nh}`;
	}

	// ---------------- Eigenschaften ----------------
	const feld = (label, html, breit = 12) => `<div class="col-${breit}"><label class="form-label small mb-0">${label}</label>${html}</div>`;
	const inp = (k, v, typ = 'text', extra = '') => `<input class="form-control form-control-sm" data-k="${k}" type="${typ}" value="${esc(v ?? '')}" ${extra}>`;
	const sel = (k, v, opts) => `<select class="form-select form-select-sm" data-k="${k}">${opts.map(([w, t]) => `<option value="${esc(w)}"${String(v ?? '') === String(w) ? ' selected' : ''}>${esc(t)}</option>`).join('')}</select>`;
	const farbFeld = (k, v, leerText = 'Standard') => `<div class="input-group input-group-sm"><input type="color" class="form-control form-control-color" data-k="${k}" value="${farbe(v, '#000000')}" ${v ? '' : 'data-leer="1"'}><button type="button" class="btn btn-outline-secondary" data-weg="${k}">${v ? 'zurück' : leerText}</button></div>`;
	const ICON_OPT = [['', '– kein Icon –'], ...Object.keys(ICONS).map((k) => [k, k])];
	const PIN_OPT = PINS.map((p) => [p, 'GPIO ' + p]);
	const SCHRIFT = [[14, 'klein (14)'], [20, 'normal (20)'], [28, 'groß (28)'], [64, 'riesig (64)']];

	function eigenschaften() {
		const ziel = $('eigenschaften');
		const e = P().elemente[auswahl];
		if (!e) { ziel.innerHTML = '<p class="text-muted small">Kein Element gewählt. Klicke ein Element auf dem Display an.</p>'; return; }
		const t = e.typ, T = TYPEN[t] || { name: t };
		const a = e.aktion || { typ: 'keine' }, q = e.quelle || { typ: '' };
		let h = `<div class="d-flex align-items-center mb-2"><strong>${esc(T.name)}</strong>
			<div class="ms-auto btn-group btn-group-sm">
				<button type="button" class="btn btn-outline-secondary" data-tu="vor" title="nach vorne"><i class="fas fa-arrow-up"></i></button>
				<button type="button" class="btn btn-outline-secondary" data-tu="zurueck" title="nach hinten"><i class="fas fa-arrow-down"></i></button>
				<button type="button" class="btn btn-outline-secondary" data-tu="kopie" title="verdoppeln"><i class="fas fa-clone"></i></button>
				<button type="button" class="btn btn-outline-danger" data-tu="weg" title="löschen"><i class="fas fa-trash"></i></button></div></div>
			<div class="row g-2 mb-2">${feld('X', inp('x', e.x, 'number'), 3)}${feld('Y', inp('y', e.y, 'number'), 3)}${feld('Breite', inp('b', e.b, 'number'), 3)}${feld('Höhe', inp('h', e.h, 'number'), 3)}</div>`;
		h += '<div class="row g-2 mb-2">';
		if (['d_text', 'd_taste', 'd_schalter', 'd_regler', 'd_seite'].includes(t)) h += feld(t === 'd_text' ? 'Text (mit Quelle: {wert} = Wert)' : 'Beschriftung', t === 'd_text' ? `<textarea class="form-control form-control-sm" rows="2" data-k="text">${esc(e.text || '')}</textarea>` : inp('text', e.text));
		if (['d_taste', 'd_schalter', 'd_seite'].includes(t)) h += feld('Icon', sel('icon', e.icon, ICON_OPT), 6);
		if (t === 'd_wert') h += feld('Titel', inp('titel', e.titel), 6) + feld('Einheit', inp('einheit', e.einheit), 3) + feld('Dezimalen', sel('dezimal', e.dezimal ?? -1, [[-1, 'wie gesendet'], [0, '0'], [1, '1'], [2, '2']]), 3) + feld('Format (optional, z. B. „Tür: {wert}“)', inp('format', e.format));
		if (t === 'd_regler' || t === 'd_balken') h += feld('Min', inp('min', e.min ?? 0, 'number'), 4) + feld('Max', inp('max', e.max ?? 100, 'number'), 4) + feld('Einheit', inp('einheit', e.einheit), 4);
		if (t === 'd_uhr') h += feld('Anzeige', sel('format', e.format || 'uhr', [['uhr', 'Uhrzeit'], ['sekunden', 'Uhrzeit mit Sekunden'], ['datum', 'Datum'], ['beides', 'Uhrzeit + Datum']]), 6);
		if (t === 'd_seite') h += feld('Ziel-Seite', sel('ziel', e.ziel ?? 0, D.seiten.map((s, i) => [i, (i + 1) + ': ' + s.titel])), 6);
		if (t === 'd_bild') h += feld('Bild', `<input type="file" accept="image/*" class="form-control form-control-sm" data-bild-ersetzen><div class="form-text">${e.datei ? esc(e.datei) : 'noch kein Bild'}</div>`);
		h += '</div><div class="row g-2 mb-2">';
		if (['d_text', 'd_taste', 'd_schalter', 'd_wert', 'd_uhr', 'd_seite'].includes(t)) h += feld('Schrift', sel('schrift', e.schrift || (t === 'd_wert' || t === 'd_uhr' ? 28 : 20), SCHRIFT), 6) + feld('Ausrichtung', sel('ausrichtung', e.ausrichtung || 'mitte', [['links', 'links'], ['mitte', 'mittig'], ['rechts', 'rechts']]), 6);
		h += feld('Hintergrund', farbFeld('farbe', e.farbe), 6) + feld('Textfarbe', farbFeld('textfarbe', e.textfarbe), 6);
		if (['d_schalter', 'd_regler', 'd_balken'].includes(t)) h += feld(t === 'd_schalter' ? 'Farbe wenn an' : 'Füllfarbe', farbFeld('farbe_an', e.farbe_an), 6);
		h += feld('Ecken rund', inp('radius', e.radius ?? '', 'number', 'min="0" max="200" placeholder="auto"'), 3) + feld('Rahmen', inp('rahmen', e.rahmen ?? 0, 'number', 'min="0" max="20"'), 3);
		if (e.rahmen) h += feld('Rahmenfarbe', farbFeld('rahmenfarbe', e.rahmenfarbe), 6);
		h += '</div>';

		// Aktion
		const mitAktion = !['d_wert', 'd_balken', 'd_uhr', 'd_text', 'd_seite'].includes(t) || (t === 'd_text' && a.typ !== 'keine');
		if (mitAktion || t === 'd_text') {
			h += `<fieldset class="border rounded p-2 mb-2"><legend class="float-none w-auto px-1 small fw-semibold mb-0">Aktion beim ${t === 'd_regler' ? 'Loslassen' : 'Antippen'}</legend><div class="row g-2">`;
			h += feld('Was passiert?', sel('aktion.typ', a.typ, [['keine', 'nichts'], ['gpio', 'GPIO / Relais schalten'], ['mqtt', 'MQTT-Nachricht senden'], ['http', 'HTTP-Adresse aufrufen'], ['seite', 'zu Seite wechseln'], ['befehl', 'Panel-Befehl']]));
			if (a.typ === 'gpio') {
				h += feld('Pin', sel('aktion.pin', a.pin ?? 25, PIN_OPT.filter(([p]) => p < 34)), 6);
				if (t === 'd_taste' || t === 'd_bild' || t === 'd_flaeche' || t === 'd_text') h += feld('Schalten', sel('aktion.wert', a.wert || 'umschalten', [['umschalten', 'umschalten'], ['an', 'einschalten'], ['aus', 'ausschalten']]), 6);
				h += `<div class="col-12 form-text">Pin im Konfigurator als ${t === 'd_regler' ? '„PWM (dimmen)“' : '„Ausgang (Relais)“'} einrichten.</div>`;
			} else if (a.typ === 'mqtt') {
				h += feld('Topic', inp('aktion.topic', a.topic, 'text', 'placeholder="z. B. cmnd/tasmota_1/POWER"'));
				if (t === 'd_schalter') h += feld('Nachricht „an“', inp('aktion.payload_an', a.payload_an ?? 'ON'), 6) + feld('Nachricht „aus“', inp('aktion.payload_aus', a.payload_aus ?? 'OFF'), 6);
				else h += feld('Nachricht' + (t === 'd_regler' ? ' ({wert} = Reglerwert)' : ''), inp('aktion.payload', a.payload ?? (t === 'd_regler' ? '{wert}' : '1')), 8);
				h += `<div class="col-4 d-flex align-items-end"><div class="form-check small"><input class="form-check-input" type="checkbox" data-k="aktion.retain" ${a.retain ? 'checked' : ''} id="kwd-ret"><label class="form-check-label" for="kwd-ret">retain</label></div></div>`;
			} else if (a.typ === 'http') {
				h += feld('Methode', sel('aktion.methode', a.methode || 'GET', [['GET', 'GET'], ['POST', 'POST'], ['PUT', 'PUT']]), 4);
				if (t === 'd_schalter') h += feld('Adresse „an“', inp('aktion.url_an', a.url_an, 'text', 'placeholder="http://192.168.1.60/cm?cmnd=Power%20On"')) + feld('Adresse „aus“', inp('aktion.url_aus', a.url_aus, 'text', 'placeholder="http://192.168.1.60/cm?cmnd=Power%20Off"'));
				else h += feld('Adresse' + (t === 'd_regler' ? ' ({wert} = Reglerwert)' : ''), inp('aktion.url', a.url, 'text', 'placeholder="http://192.168.1.60/…"'));
				if (a.methode && a.methode !== 'GET') h += feld('Inhalt (Body)', inp('aktion.body', a.body, 'text', 'placeholder=\'{"wert": {wert}}\''));
			} else if (a.typ === 'seite') {
				h += feld('Ziel-Seite', sel('aktion.ziel', a.ziel ?? 0, D.seiten.map((s, i) => [i, (i + 1) + ': ' + s.titel])), 8);
			} else if (a.typ === 'befehl') {
				const bf = (a.befehl && a.befehl.aktion) || 'helligkeit';
				h += feld('Befehl', sel('aktion.befehl.aktion', bf, [['helligkeit', 'Helligkeit setzen'], ['schlafen', 'Display aus (Schoner)'], ['wecken', 'Display an'], ['sperren', 'Panel sperren (PIN)'], ['neu_laden', 'Design neu laden'], ['update', 'Update suchen/installieren'], ['neustart', 'Neustart']]), 8);
				if (bf === 'helligkeit' && t !== 'd_regler') h += feld('Wert %', inp('aktion.befehl.wert', a.befehl && a.befehl.wert != null ? a.befehl.wert : 50, 'number', 'min="5" max="100"'), 4);
			}
			h += '</div></fieldset>';
		}
		// Quelle
		if (['d_text', 'd_schalter', 'd_regler', 'd_wert', 'd_balken'].includes(t)) {
			h += `<fieldset class="border rounded p-2 mb-2"><legend class="float-none w-auto px-1 small fw-semibold mb-0">Anzeige-Wert (Quelle)</legend><div class="row g-2">`;
			h += feld('Woher kommt der Wert?', sel('quelle.typ', q.typ || '', [['', t === 'd_schalter' || t === 'd_regler' ? (a.typ === 'gpio' ? 'vom geschalteten Pin' : 'keine (nur merken)') : 'keine'], ['mqtt', 'MQTT-Topic'], ['gpio', 'GPIO-Pin (Eingang/Ausgang/Analog)']]));
			if (q.typ === 'mqtt') h += feld('Topic', inp('quelle.topic', q.topic, 'text', 'placeholder="z. B. stat/tasmota_1/POWER oder tele/…/SENSOR"')) + feld('JSON-Schlüssel (optional, z. B. AM2301.Temperature)', inp('quelle.schluessel', q.schluessel));
			if (q.typ === 'gpio') h += feld('Pin', sel('quelle.pin', q.pin ?? 34, PIN_OPT), 6);
			if (t === 'd_schalter') h += '<div class="col-12 form-text">An = 1, on, an, true, ein, open.</div>';
			h += '</div></fieldset>';
		}
		ziel.innerHTML = h;
	}

	function setzeWert(e, k, v) {
		const teile = k.split('.');
		let o = e;
		for (let i = 0; i < teile.length - 1; i++) { if (typeof o[teile[i]] !== 'object' || !o[teile[i]]) o[teile[i]] = {}; o = o[teile[i]]; }
		const last = teile[teile.length - 1];
		if (v === '' || v == null) delete o[last]; else o[last] = v;
	}
	const ZAHLEN = new Set(['x', 'y', 'b', 'h', 'schrift', 'radius', 'rahmen', 'min', 'max', 'dezimal', 'ziel', 'aktion.pin', 'aktion.ziel', 'quelle.pin', 'aktion.befehl.wert']);
	$('eigenschaften').addEventListener('input', (ev) => {
		const f = ev.target, k = f.dataset.k, e = P().elemente[auswahl];
		if (!k || !e) return;
		let v = f.type === 'checkbox' ? f.checked : f.value;
		if (ZAHLEN.has(k) && v !== '') v = parseInt(v, 10) || 0;
		if (k === 'dezimal' && v === -1) v = '';
		if (k === 'quelle.typ' && !v) { delete e.quelle; }
		else setzeWert(e, k, v);
		if (['x', 'y', 'b', 'h'].includes(k)) begrenzen(e);
		merken();
		zeichnen();
		if (f.tagName === 'SELECT' || k === 'rahmen' || f.type === 'checkbox') eigenschaften();
	});
	$('eigenschaften').addEventListener('change', (ev) => { if (ev.target.type === 'color') eigenschaften(); });
	$('eigenschaften').addEventListener('click', (ev) => {
		const e = P().elemente[auswahl];
		if (!e) return;
		const weg = ev.target.closest('[data-weg]');
		if (weg) {
			const k = weg.dataset.weg;
			if (e[k]) delete e[k]; else e[k] = k === 'textfarbe' ? '#E8EAED' : k === 'farbe_an' ? '#F5A623' : '#1C2029';
			merken(); zeichnen(); eigenschaften();
			return;
		}
		const tu = ev.target.closest('[data-tu]');
		if (!tu) return;
		const L = P().elemente;
		if (tu.dataset.tu === 'weg') { L.splice(auswahl, 1); auswahl = null; }
		else if (tu.dataset.tu === 'kopie') kopieren();
		else if (tu.dataset.tu === 'vor' && auswahl < L.length - 1) { [L[auswahl], L[auswahl + 1]] = [L[auswahl + 1], L[auswahl]]; auswahl++; }
		else if (tu.dataset.tu === 'zurueck' && auswahl > 0) { [L[auswahl], L[auswahl - 1]] = [L[auswahl - 1], L[auswahl]]; auswahl--; }
		merken(); zeichnen(); eigenschaften();
	});
	$('eigenschaften').addEventListener('change', async (ev) => {
		if (!ev.target.matches('[data-bild-ersetzen]') || !ev.target.files[0]) return;
		const e = P().elemente[auswahl];
		await bildSetzen(e, ev.target.files[0]);
		merken(); zeichnen(); eigenschaften();
	});

	function begrenzen(e) {
		e.b = Math.max(8, Math.min(W(), e.b | 0));
		e.h = Math.max(8, Math.min(nutzH(), e.h | 0));
		e.x = Math.max(0, Math.min(W() - e.b, e.x | 0));
		e.y = Math.max(0, Math.min(nutzH() - e.h, e.y | 0));
	}
	function freiePos(b, h) {  // erster freier Platz im Raster
		const L = P().elemente;
		for (let y = 8; y + h <= nutzH(); y += 8)
			for (let x = 8; x + b <= W(); x += 8)
				if (!L.some((e) => x < e.x + e.b && x + b > e.x && y < e.y + e.h && y + h > e.y)) return { x, y };
		return { x: 8, y: 8 };
	}
	function einfuegen(el) {
		const e = JSON.parse(JSON.stringify(el));
		e.b = Math.min(e.b, W()); e.h = Math.min(e.h, nutzH());
		if (e.x == null || e.y == null) Object.assign(e, freiePos(e.b, e.h), e.x != null ? { x: e.x } : {});
		begrenzen(e);
		P().elemente.push(e);
		auswahl = P().elemente.length - 1;
	}
	function kopieren() {
		const e = P().elemente[auswahl];
		if (!e) return;
		const k = JSON.parse(JSON.stringify(e));
		k.x += 12; k.y += 12; begrenzen(k);
		P().elemente.push(k);
		auswahl = P().elemente.length - 1;
	}

	// ---------------- Palette, Vorlagen, Bilder ----------------
	$('palette').addEventListener('click', (ev) => {
		const b = ev.target.closest('[data-typ]');
		if (!b) return;
		const T = TYPEN[b.dataset.typ];
		if (b.dataset.typ === 'd_bild') { $('bild-datei').click(); return; }
		einfuegen({ typ: b.dataset.typ, b: T.b, h: T.h, ...JSON.parse(JSON.stringify(T.neu)) });
		merken(); zeichnen(); eigenschaften();
	});
	$('vorlage').onchange = () => {
		const v = VORLAGEN[$('vorlage').value];
		$('vorlage').value = '';
		if (!v) return;
		// Gruppe als Block an freier Stelle
		const hoehe = Math.max(...v.el.map((e) => (e.y || 0) + e.h)), breite = Math.max(...v.el.map((e) => (e.x || 0) + e.b));
		const p = freiePos(Math.min(breite, W()), Math.min(hoehe, nutzH()));
		const start = P().elemente.length;
		v.el.forEach((e) => einfuegen({ ...e, x: p.x + (e.x || 0), y: p.y + (e.y || 0) }));
		auswahl = start;
		merken(); zeichnen(); eigenschaften();
		meld('Vorlage „' + v.name + '“ eingefügt. Adressen/Topics rechts anpassen.', 'ok');
	};
	$('seitenvorlage').onchange = () => {
		const v = SEITEN_VORLAGEN[$('seitenvorlage').value];
		$('seitenvorlage').value = '';
		if (!v) return;
		const s = v.seite(W(), nutzH());
		s.elemente.forEach((e) => { e.x = snap(e.x); e.y = snap(e.y); e.b = snap(e.b); });
		if (P().elemente.length) { D.seiten.push(s); seite = D.seiten.length - 1; }
		else { s.hintergrund = P().hintergrund; D.seiten[seite] = s; }
		s.elemente.forEach(begrenzen);
		auswahl = null;
		merken(); zeichnen(); eigenschaften();
	};
	function bildLaden(file) {
		return new Promise((res, rej) => {
			const r = new FileReader();
			r.onload = () => { const img = new Image(); img.onload = () => res(img); img.onerror = () => rej(new Error('Bild kann nicht gelesen werden')); img.src = r.result; };
			r.readAsDataURL(file);
		});
	}
	// Bild auf höchstens Displaygröße verkleinern und als JPEG speichern (Panel dekodiert JPEG/PNG)
	async function bildSetzen(e, file) {
		const img = await bildLaden(file);
		const max = Math.max(W(), nutzH());
		const f = Math.min(1, max / Math.max(img.width, img.height));
		const c = document.createElement('canvas');
		c.width = Math.round(img.width * f); c.height = Math.round(img.height * f);
		c.getContext('2d').drawImage(img, 0, 0, c.width, c.height);
		const url = c.toDataURL('image/jpeg', 0.85);
		let n = 1;
		while (D.bilder['/bild' + n + '.jpg']) n++;
		if (e.datei && D.bilder[e.datei] && !alleElemente().some((x) => x !== e && x.datei === e.datei)) { delete D.bilder[e.datei]; }
		e.datei = '/bild' + n + '.jpg';
		D.bilder[e.datei] = url;
		return c;
	}
	const alleElemente = () => D.seiten.flatMap((s) => s.elemente);
	$('bild-datei').onchange = async () => {
		const file = $('bild-datei').files[0];
		$('bild-datei').value = '';
		if (!file) return;
		try {
			const e = { typ: 'd_bild', b: 160, h: 120, radius: 8 };
			const c = await bildSetzen(e, file);
			const f = Math.min(1, (W() - 16) / c.width, (nutzH() - 16) / c.height);
			e.b = snap(c.width * f); e.h = snap(c.height * f);
			einfuegen(e);
			merken(); zeichnen(); eigenschaften();
		} catch (err) { meld(err.message, 'fehler'); }
	};

	// ---------------- Ziehen & Größe ändern ----------------
	let zug = null;
	geraet.addEventListener('pointerdown', (ev) => {
		const el = ev.target.closest('[data-i]');
		if (!el) { if (ev.target.closest('[data-flaeche]')) { auswahl = null; zeichnen(); eigenschaften(); } return; }
		const i = +el.dataset.i;
		if (auswahl !== i) { auswahl = i; zeichnen(); eigenschaften(); }
		const e = P().elemente[i];
		zug = { e, griff: !!ev.target.closest('[data-griff]'), sx: ev.clientX, sy: ev.clientY, x: e.x, y: e.y, b: e.b, h: e.h };
		geraet.setPointerCapture(ev.pointerId);
		ev.preventDefault();
	});
	geraet.addEventListener('pointermove', (ev) => {
		if (!zug) return;
		const dx = (ev.clientX - zug.sx) / zoom, dy = (ev.clientY - zug.sy) / zoom, e = zug.e;
		if (zug.griff) { e.b = snap(zug.b + dx); e.h = snap(zug.h + dy); }
		else { e.x = snap(zug.x + dx); e.y = snap(zug.y + dy); }
		begrenzen(e);
		zeichnen();
	});
	const zugEnde = () => { if (zug) { zug = null; merken(); eigenschaften(); } };
	geraet.addEventListener('pointerup', zugEnde);
	geraet.addEventListener('pointercancel', zugEnde);
	document.addEventListener('keydown', (ev) => {
		if (auswahl == null || /INPUT|TEXTAREA|SELECT/.test(document.activeElement.tagName) || !box.contains(document.activeElement) && document.activeElement !== document.body) return;
		const e = P().elemente[auswahl];
		if (!e) return;
		const s = ev.shiftKey ? 8 : 1;
		if (ev.key === 'Delete' || ev.key === 'Backspace') { P().elemente.splice(auswahl, 1); auswahl = null; }
		else if ((ev.ctrlKey || ev.metaKey) && ev.key.toLowerCase() === 'd') kopieren();
		else if (ev.key === 'ArrowLeft') e.x -= s;
		else if (ev.key === 'ArrowRight') e.x += s;
		else if (ev.key === 'ArrowUp') e.y -= s;
		else if (ev.key === 'ArrowDown') e.y += s;
		else return;
		ev.preventDefault();
		if (P().elemente[auswahl]) begrenzen(P().elemente[auswahl]);
		merken(); zeichnen(); eigenschaften();
	});

	// ---------------- Seiten ----------------
	$('seiten').addEventListener('click', (ev) => {
		const b = ev.target.closest('button');
		if (!b) return;
		if (b.dataset.seite != null) seite = +b.dataset.seite;
		else if ('seiteNeu' in b.dataset) { D.seiten.push({ titel: 'Seite ' + (D.seiten.length + 1), hintergrund: '', elemente: [] }); seite = D.seiten.length - 1; }
		else if ('seiteName' in b.dataset) { const n = prompt('Name der Seite:', P().titel); if (n) P().titel = n.trim().slice(0, 24); }
		else if ('seiteLinks' in b.dataset && seite > 0) { [D.seiten[seite - 1], D.seiten[seite]] = [D.seiten[seite], D.seiten[seite - 1]]; seite--; }
		else if ('seiteWeg' in b.dataset) { if (!confirm('Seite „' + P().titel + '“ mit allen Elementen löschen?')) return; D.seiten.splice(seite, 1); seite = Math.max(0, seite - 1); }
		auswahl = null;
		merken(); zeichnen(); eigenschaften();
	});
	$('hintergrund').oninput = () => { P().hintergrund = $('hintergrund').value; merken(); zeichnen(); };
	$('hintergrund-weg').onclick = () => { P().hintergrund = ''; merken(); zeichnen(); };
	$('ausrichtung').onchange = () => { D.ausrichtung = $('ausrichtung').value; alleElemente().forEach(begrenzen); merken(); zeichnen(); meld('Das Panel muss im Konfigurator auf dieselbe Ausrichtung eingestellt sein.'); };
	$('kopfzeile').onchange = () => { D.kopfzeile = $('kopfzeile').checked; alleElemente().forEach(begrenzen); merken(); zeichnen(); };
	$('navigation').onchange = () => { D.navigation = $('navigation').value; alleElemente().forEach(begrenzen); merken(); zeichnen(); };

	// ---------------- Export / Import ----------------
	$('export').onclick = () => {
		const a = document.createElement('a');
		a.href = URL.createObjectURL(new Blob([JSON.stringify(D, null, 1)], { type: 'application/json' }));
		a.download = 'kirawt32-design-' + new Date().toISOString().slice(0, 10) + '.json';
		a.click();
	};
	$('import').onclick = () => $('import-datei').click();
	$('import-datei').onchange = async () => {
		const f = $('import-datei').files[0];
		$('import-datei').value = '';
		if (!f) return;
		try {
			const d = JSON.parse(await f.text());
			if (!d || !Array.isArray(d.seiten)) throw new Error('Keine Design-Datei.');
			D = Object.assign(leer(), d);
			seite = 0; auswahl = null;
			merken(); zeichnen(); eigenschaften();
			meld('Design importiert ✓', 'ok');
		} catch (e) { meld('Import fehlgeschlagen: ' + e.message, 'fehler'); }
	};
	$('neu').onclick = () => {
		if (!confirm('Ganzes Design verwerfen und neu beginnen? (Vorher „Exportieren“, falls du es behalten willst.)')) return;
		D = leer(); seite = 0; auswahl = null;
		merken(); zeichnen(); eigenschaften();
	};

	// ---------------- Verbindung ----------------
	const status = (t, ok) => { const b = $('status'); b.textContent = t; b.className = 'badge ' + (ok ? 'text-bg-success' : 'text-bg-secondary'); };
	const verbunden = (ja) => {
		$('usb').hidden = ja; $('wlan-box').hidden = ja; $('trennen').hidden = !ja;
		if (!ja) status('nicht verbunden', false);
	};
	let panelInfo = null;
	async function verbinden(perWlan) {
		const s = S();
		if (!s) { meld('Verbindungsskript fehlt (kirawt32.js).', 'fehler'); return; }
		try {
			if (s.offen()) await s.schliessen();
			status('verbinde …', false);
			const info = perWlan ? await window.kwWlanVerbinden($('adresse').value) : (await s.oeffnen(), await s.info());
			s.verbunden(info);
		} catch (e) {
			if (e.name !== 'NotFoundError') meld(e.message, 'fehler');
			await s.schliessen();
			verbunden(false);
		}
	}
	function angemeldet(info) {
		panelInfo = info;
		verbunden(true);
		status(S().beschreibung(), true);
		if (panelInfo.ip && panelInfo.ip !== '0.0.0.0') $('adresse').value = panelInfo.ip;
		{
			if (panelInfo.modus !== 'standard') meld('Hinweis: Das Panel läuft im Home-Assistant-Betrieb. Designs werden nur im Standard-Betrieb angezeigt (Konfigurator → Betriebsart).', 'fehler');
			else meld('Verbunden ✓' + (panelInfo.speicher && panelInfo.speicher.ok ? ' Speicher frei: ' + Math.round((panelInfo.speicher.gesamt - panelInfo.speicher.belegt) / 1024) + ' KB' : ''), 'ok');
			const quer = panelInfo.breite > panelInfo.hoehe;
			if (panelInfo.breite && quer !== (D.ausrichtung === 'quer')) meld('Achtung: Das Panel steht im ' + (quer ? 'Querformat' : 'Hochformat') + ', der Entwurf im ' + (quer ? 'Hochformat' : 'Querformat') + '. Oben umstellen oder im Konfigurator die Ausrichtung ändern.', 'fehler');
		}
	}
	try { $('adresse').value = (window.kwLetzteAdresse && window.kwLetzteAdresse()) || ''; } catch {}
	$('usb').onclick = () => verbinden(false);
	$('wlan').onclick = () => verbinden(true);
	$('adresse').addEventListener('keydown', (e) => { if (e.key === 'Enter') { e.preventDefault(); verbinden(true); } });
	$('trennen').onclick = async () => { await S().schliessen(); };
	const warteAufSkript = setInterval(() => {
		if (!S()) return;
		clearInterval(warteAufSkript);
		S().beimTrennen.push(() => { verbunden(false); panelInfo = null; meld('Verbindung getrennt.'); });
		S().beimVerbinden.push(angemeldet);
		if (S().offen() && S().panel) angemeldet(S().panel);  // schon in einer anderen Karte verbunden
		if (window.kwLeiste) window.kwLeiste($('usb').parentElement, $('trennen'));
	}, 200);

	// Datei in Stücken übertragen (Base64), jedes Stück wird vom Panel bestätigt
	const b64 = (bytes) => { let s = ''; for (let i = 0; i < bytes.length; i += 0x8000) s += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000)); return btoa(s); };
	async function dateiSenden(name, bytes, fort) {
		const STUECK = 2250;  // Bytes -> 3000 Zeichen Base64
		const teile = Math.max(1, Math.ceil(bytes.length / STUECK));
		for (let i = 0; i < teile; i++) {
			const teil = bytes.subarray(i * STUECK, (i + 1) * STUECK);
			await S().senden({ cmd: 'datei', name, teil: i, letzter: i === teile - 1, b64: b64(teil) }, ['ok'], 6000);
			fort && fort((i + 1) / teile);
		}
	}
	async function dateiLesen(name) {
		const teile = [];
		let ab = 0, groesse = 1;
		while (ab < groesse) {
			const r = await S().senden({ cmd: 'datei_lesen', name, ab }, ['datei'], 6000);
			groesse = r.groesse;
			const bin = atob(r.b64 || '');
			if (!bin.length) break;
			const u = new Uint8Array(bin.length);
			for (let i = 0; i < bin.length; i++) u[i] = bin.charCodeAt(i);
			teile.push(u);
			ab += u.length;
		}
		const out = new Uint8Array(teile.reduce((s, t) => s + t.length, 0));
		let p = 0;
		for (const t of teile) { out.set(t, p); p += t.length; }
		return out;
	}
	const fertigesLayout = () => {
		const L = JSON.parse(JSON.stringify(D));
		delete L.bilder;
		L.seiten.forEach((s) => { if (!s.hintergrund) delete s.hintergrund; s.elemente.forEach((e) => Object.keys(e).forEach((k) => k.startsWith('_') && delete e[k])); });
		return L;
	};
	const dataUrlBytes = (u) => { const bin = atob(u.split(',')[1]); const a = new Uint8Array(bin.length); for (let i = 0; i < bin.length; i++) a[i] = bin.charCodeAt(i); return a; };

	$('senden').onclick = async () => {
		if (!S() || !S().offen()) { meld('Erst per USB oder WLAN mit dem Panel verbinden.', 'fehler'); return; }
		const knopf = $('senden');
		knopf.disabled = true;
		try {
			const genutzt = new Set(alleElemente().filter((e) => e.typ === 'd_bild' && e.datei).map((e) => e.datei));
			const bilder = [...genutzt].filter((n) => D.bilder[n]);
			const layout = new TextEncoder().encode(JSON.stringify(fertigesLayout()));
			const gesamt = bilder.reduce((s, n) => s + D.bilder[n].length * 0.75, 0) + layout.length;
			if (panelInfo && panelInfo.speicher && panelInfo.speicher.gesamt && gesamt > panelInfo.speicher.gesamt * 0.9) throw new Error('Das Design ist zu groß für den Panel-Speicher (' + Math.round(gesamt / 1024) + ' KB). Bilder verkleinern oder entfernen.');
			let fertig = 0;
			for (const n of bilder) {
				const bytes = dataUrlBytes(D.bilder[n]);
				await dateiSenden(n, bytes, (f) => meld('Übertrage Bild ' + n + ' … ' + Math.round(f * 100) + ' %'));
				fertig += bytes.length;
			}
			await dateiSenden('/layout.json', layout, (f) => meld('Übertrage Design … ' + Math.round(f * 100) + ' %'));
			await S().senden({ cmd: 'layout_neu' }, ['ok']);
			meld('Übertragen ✓ Das Panel zeigt jetzt das neue Design.' + (panelInfo && panelInfo.modus !== 'standard' ? ' (Sichtbar erst im Standard-Betrieb – Konfigurator → Betriebsart.)' : ''), 'ok');
		} catch (e) { meld('Übertragung fehlgeschlagen: ' + e.message, 'fehler'); }
		knopf.disabled = false;
	};
	$('laden').onclick = async () => {
		if (!S() || !S().offen()) { meld('Erst per USB oder WLAN mit dem Panel verbinden.', 'fehler'); return; }
		if (alleElemente().length && !confirm('Den aktuellen Entwurf durch das Design vom Panel ersetzen?')) return;
		try {
			meld('Lade Design vom Panel …');
			const L = JSON.parse(new TextDecoder().decode(await dateiLesen('/layout.json')));
			const neu = Object.assign(leer(), L, { bilder: {} });
			for (const e of neu.seiten.flatMap((s) => s.elemente)) {
				if (e.typ === 'd_bild' && e.datei && !neu.bilder[e.datei]) {
					try { neu.bilder[e.datei] = 'data:image/jpeg;base64,' + b64(await dateiLesen(e.datei)); } catch { /* Bild fehlt */ }
				}
			}
			D = neu; seite = 0; auswahl = null;
			merken(); zeichnen(); eigenschaften();
			meld('Design vom Panel geladen ✓', 'ok');
		} catch (e) { meld(/nicht gefunden/i.test(e.message) ? 'Auf dem Panel ist noch kein Design gespeichert.' : 'Laden fehlgeschlagen: ' + e.message, 'fehler'); }
	};

	zeichnen();
	eigenschaften();
})();
