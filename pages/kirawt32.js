/* KiraWT32 – Skript für die KeyLink-Bereiche Loader, Konfigurator und Layout.
   Konfigurator: Einstellungen per Web Serial (USB). Protokoll: JSON-Zeile senden, Antworten beginnen mit "@KW ". */
(() => {
	'use strict';
	if (window.__kirawt32) return;
	window.__kirawt32 = true;

	const q = (n, root = document) => root.querySelector(`[data-kw="${n}"]`);
	const esc = (s) => String(s).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));

	const BASIS = new URL('.', document.currentScript ? document.currentScript.src : 'https://kirakodo.github.io/KiraWT32/').href;
	const FW = BASIS + 'firmware/';
	const manifest = () => fetch(FW + 'manifest.json', { cache: 'no-store' }).then((r) => r.json());
	const vEl = q('version');
	if (vEl) manifest().then((m) => (vEl.textContent = m.version)).catch(() => (vEl.textContent = 'unbekannt'));

	if (!('serial' in navigator)) document.querySelectorAll('[data-kw-kein-serial]').forEach((e) => (e.hidden = false));

	let panelName = 'kirawt32-panel1';
	const setPanelName = (n) => {
		panelName = n || 'kirawt32-panel1';
		document.querySelectorAll('[data-kw-panelname]').forEach((e) => (e.textContent = panelName));
	};

	// ---------------- Layout: Beispiel ----------------
	const beispiel = {
		navigation: 'tabs',
		spalten: 2,
		startseite_nach: 300,
		sperre: { pin: '', nach_sekunden: 0 },
		seiten: [
			{ titel: 'Start', elemente: [
				{ typ: 'uhr', breite: 2, hoehe: 2 },
				{ typ: 'wetter', entity: 'weather.forecast_home', breite: 2 },
				{ typ: 'licht', entity: 'light.wohnzimmer', name: 'Wohnzimmer' },
				{ typ: 'schalter', entity: 'switch.kaffeemaschine', name: 'Kaffee', icon: 'steckdose' },
				{ typ: 'sensor', entity: 'sensor.aussentemperatur', name: 'Außen' },
				{ typ: 'szene', entity: 'scene.filmabend', name: 'Filmabend' }
			]},
			{ titel: 'Klima', elemente: [
				{ typ: 'thermostat', entity: 'climate.wohnzimmer', breite: 2, hoehe: 2 },
				{ typ: 'rollo', entity: 'cover.wohnzimmer', breite: 2, hoehe: 2 },
				{ typ: 'sensor', entity: 'sensor.luftfeuchtigkeit', name: 'Feuchte' }
			]},
			{ titel: 'Medien', elemente: [
				{ typ: 'media', entity: 'media_player.wohnzimmer', breite: 2, hoehe: 2 },
				{ typ: 'kamera', entity: 'camera.haustuer', breite: 2, hoehe: 2, intervall: 10 },
				{ typ: 'alarm', entity: 'alarm_control_panel.haus', breite: 2 }
			]}
		]
	};
	const beispielText = JSON.stringify(beispiel, null, 2);
	const bsp = q('beispiel');
	if (bsp) {
		bsp.textContent = beispielText;
		const kop = q('beispiel-kopieren');
		kop.onclick = async () => {
			await navigator.clipboard.writeText(beispielText);
			const alt = kop.innerHTML;
			kop.textContent = 'Kopiert ✓';
			setTimeout(() => (kop.innerHTML = alt), 2000);
		};
		q('beispiel-laden').onclick = () => {
			const a = document.createElement('a');
			a.href = URL.createObjectURL(new Blob([beispielText], { type: 'application/json' }));
			a.download = panelName + '.json';
			a.click();
		};
	}

	// ---------------- Loader: eigener Installer (esptool-js) ----------------
	// Konfigurator gibt den USB-Anschluss frei, bevor installiert wird (wird unten gesetzt)
	let konfigTrennen = async () => {};
	const lbox = document.getElementById('kw-loader');
	if (lbox) {
		const el = (n) => q(n, lbox) || document.createElement('div');  // fehlende Elemente (ältere Loader.php) stören nicht
		const konsole = el('konsole'), konsoleAn = el('konsole-an'), fort = el('fortschritt'), balken = el('balken'), schritt = el('schritt');
		const ausgabe = (t) => { konsole.textContent += t; konsole.scrollTop = konsole.scrollHeight; };
		konsoleAn.onchange = () => (konsole.hidden = !konsoleAn.checked);
		const zeige = (text, proz, art = '') => {
			fort.hidden = false;
			schritt.textContent = text;
			schritt.className = art === 'ok' ? 'text-success fw-semibold' : art === 'fehler' ? 'text-danger fw-semibold' : '';
			if (proz != null) { balken.style.width = proz + '%'; balken.textContent = Math.round(proz) + ' %'; }
			balken.className = 'progress-bar' + (art === 'ok' ? ' bg-success' : art === 'fehler' ? ' bg-danger' : '');
		};
		const HERSTELLER = { 0xc8: 'GigaDevice', 0xef: 'Winbond', 0x20: 'XMC', 0x68: 'Boya', 0x5e: 'Zbit', 0x0b: 'XTX', 0x1c: 'EON', 0x9d: 'ISSI', 0xc2: 'Macronix' };
		let port = null, transport = null, loader = null, m = null, flashMb = 0, empfohlen = null;

		const varianten = () => m.varianten || [{ id: '4mb', name: '4 MB Flash', flash_mb: 4, teile: m.teile, komplett: m.komplett }];
		async function schliessen() {
			try { if (transport) await transport.disconnect(); else if (port && port.readable) await port.close(); } catch {}
			port = transport = loader = null;
			el('geprueft').hidden = true;
			el('pruefen').disabled = false;
		}
		const fehler = (e) => {
			if (e && e.name === 'NotFoundError') zeige('Kein Anschluss gewählt.', null, 'fehler');
			else { zeige('Fehler: ' + (e && e.message ? e.message : e), null, 'fehler'); ausgabe('\n' + (e && e.stack ? e.stack : e) + '\n'); }
		};

		// Schritt 1: Gerät prüfen (Chip, Flash, MAC) und passende Variante wählen
		const pruefen = async () => {
			if (!('serial' in navigator)) { zeige('Dieser Browser kann nicht auf USB zugreifen (Chrome oder Edge verwenden).', null, 'fehler'); return; }
			el('pruefen').disabled = true;
			konsole.textContent = '';
			try {
				await schliessen();
				el('pruefen').disabled = true;
				await konfigTrennen();
				port = await navigator.serial.requestPort();
				zeige('Prüfe das Gerät …', 0);
				const [{ ESPLoader, Transport }, man] = await Promise.all([import(BASIS + 'esptool/esptool.js'), manifest()]);
				m = man;
				const terminal = { clean: () => {}, writeLine: (t) => ausgabe(t + '\n'), write: (t) => ausgabe(t) };
				transport = new Transport(port, false);
				loader = new ESPLoader({ transport, baudrate: 460800, romBaudrate: 115200, terminal, debugLogging: false });
				const chip = await loader.main();
				if (!/^ESP32(?!-?[SCHP]\d)/i.test(chip)) throw new Error('Unerwarteter Chip: ' + chip + ' (erwartet: ESP32 wie im WT32-SC01)');
				const merkmale = await loader.chip.getChipFeatures(loader);
				const quarz = await loader.chip.getCrystalFreq(loader);
				const mac = await loader.chip.readMac(loader);
				const id = await loader.readFlashId();
				const groesse = await loader.detectFlashSize();
				flashMb = groesse ? parseInt(groesse, 10) / (/KB/i.test(groesse) ? 1024 : 1) : 0;
				const herst = HERSTELLER[id & 0xff] || ('ID 0x' + (id & 0xff).toString(16));
				const karte = (k, v) => `<div class="col-6 col-md-4"><div class="border rounded p-2 small h-100"><span class="text-muted">${k}</span><br><strong class="text-break">${esc(v)}</strong></div></div>`;
				el('scan').innerHTML = [
					['Chip', chip], ['Merkmale', merkmale.join(', ')], ['Flash', (groesse || 'unbekannt') + ' (' + herst + ')'],
					['Quarz', quarz + ' MHz'], ['MAC', mac], ['PSRAM', 'erkennt die Firmware selbst']
				].map(([k, v]) => karte(k, v)).join('');
				// größte Variante, die in den Flash passt
				const passend = varianten().filter((v) => !flashMb || v.flash_mb <= flashMb).sort((x, y) => y.flash_mb - x.flash_mb);
				const sel = el('variante');
				sel.innerHTML = varianten().map((v) => `<option value="${v.id}"${flashMb && v.flash_mb > flashMb ? ' disabled' : ''}>${esc(v.name)}${passend[0] && passend[0].id === v.id ? ' (empfohlen)' : ''}</option>`).join('');
				empfohlen = passend[0] ? passend[0].id : null;
				if (empfohlen) sel.value = empfohlen;
				el('geprueft').hidden = false;
				el('pruefen').disabled = false;
				zeige('Gerät erkannt. Firmware ' + m.version + ', Variante „' + (passend[0] ? passend[0].name : '?') + '“ ausgewählt.', 0);
			} catch (e) { fehler(e); await schliessen(); }
		};

		el('abbrechen').onclick = async () => { await schliessen(); fort.hidden = true; };

		// Schritt 2: installieren (Verbindung aus Schritt 1 bleibt offen)
		const installieren = async () => {
			if (!loader) return;
			const knopf = el('installieren');
			knopf.disabled = el('abbrechen').disabled = true;
			try {
				const v = varianten().find((x) => x.id === (el('variante').value || empfohlen)) || varianten()[0];
				const loeschen = el('loeschen').checked;
				const teile = loeschen ? [v.komplett] : v.teile;
				zeige('Lade Firmware ' + m.version + ' (' + v.name + ') …', 0);
				const dateien = await Promise.all(teile.map(async (t) => {
					const r = await fetch(FW + t.datei, { cache: 'no-store' });
					if (!r.ok) throw new Error('Datei ' + t.datei + ' nicht gefunden (' + r.status + ')');
					return { data: new Uint8Array(await r.arrayBuffer()), address: t.adresse };
				}));
				const gesamt = dateien.reduce((s, d) => s + d.data.length, 0);
				const fertig = new Array(dateien.length).fill(0);
				zeige(loeschen ? 'Lösche Speicher und installiere …' : 'Installiere …', 0);
				await loader.writeFlash({
					fileArray: dateien, flashSize: 'keep', flashMode: 'keep', flashFreq: 'keep',
					eraseAll: loeschen, compress: true,
					reportProgress: (i, geschrieben, total) => {
						fertig[i] = dateien[i].data.length * (geschrieben / total);
						zeige('Installiere … (Teil ' + (i + 1) + ' von ' + dateien.length + ')', 100 * fertig.reduce((a, b) => a + b, 0) / gesamt);
					}
				});
				await loader.after('hard_reset');
				zeige('Fertig ✓ Version ' + m.version + ' (' + v.name + ') ist installiert. Das Panel startet neu. Weiter bei „Panel einrichten“.', 100, 'ok');
			} catch (e) { fehler(e); }
			knopf.disabled = el('abbrechen').disabled = false;
			await schliessen();
		};
		if (q('pruefen', lbox)) {
			el('pruefen').onclick = pruefen;
			el('installieren').onclick = installieren;
		} else {  // ältere Loader.php ohne „Gerät prüfen“: beides nacheinander
			el('installieren').onclick = async () => { await pruefen(); if (loader) await installieren(); };
		}
	}

	// ---------------- Konfigurator ----------------
	const box = document.getElementById('kw-konfigurator');
	if (!box) return;
	const form = q('form', box);
	const logEl = q('log', box);
	let port = null, reader = null, writer = null, puffer = '', warteAuf = null, haUrl = '';

	const log = (t) => {
		logEl.textContent += t + '\n';
		if (logEl.textContent.length > 40000) logEl.textContent = logEl.textContent.slice(-30000);
		logEl.scrollTop = logEl.scrollHeight;
	};
	const meldung = (t, art = '') => { const m = q('meldung', box); m.textContent = t; m.className = 'mt-2 mb-0 fw-semibold' + (art === 'ok' ? ' text-success' : art === 'fehler' ? ' text-danger' : ''); };
	const status = (t, ok) => { const b = q('status', box); b.textContent = t; b.className = 'badge ' + (ok ? 'text-bg-success' : 'text-bg-secondary'); };
	form.querySelectorAll('input[type=range]').forEach((r) => {
		const w = form.querySelector(`output[data-fuer="${r.name}"]`);
		r.upd = () => w && (w.textContent = r.value + ' %');
		r.addEventListener('input', r.upd);
	});

	// Abschnitte ein-/ausblenden: data-kw-wenn="feld" (Schalter) oder "feld=wert"
	const sichtbar = () => {
		form.querySelectorAll('[data-kw-wenn]').forEach((el) => {
			const [n, w] = el.dataset.kwWenn.split('=');
			const f = form.elements[n];
			el.hidden = w === undefined ? !f.checked : f.value !== w;
		});
		const dp = form.dashboard.value.trim() || form.panel_name.value.trim() || panelName;
		const basis = (form.ha_url.value.trim() || 'http://homeassistant.local:8123').replace(/\/+$/, '');
		q('dash-link', box).textContent = basis + '/' + (dp === 'lovelace' ? 'lovelace' : dp);
		setPanelName(form.panel_name.value.trim());
	};
	form.addEventListener('input', sichtbar);
	form.addEventListener('change', sichtbar);

	// GPIO-Tabelle aus den freien Pins, die das Panel meldet
	const gpioBody = q('gpio', box);
	const MODI = [['aus', 'aus'], ['eingang', 'Eingang'], ['ausgang', 'Ausgang (Relais)'], ['pwm', 'PWM (dimmen)'], ['analog', 'Analog (mV)']];
	function gpioTabelle(pins, belegt) {
		const nach = Object.fromEntries((belegt || []).map((g) => [g.pin, g]));
		gpioBody.innerHTML = (pins || []).map((p) => {
			const g = nach[p.pin] || {};
			const modi = MODI.filter(([m]) => m === 'aus' || m === 'eingang' || ((m === 'ausgang' || m === 'pwm') && p.ausgang) || (m === 'analog' && p.analog));
			return `<tr data-pin="${p.pin}"><td>${p.pin}</td>` +
				`<td><select class="form-select form-select-sm" data-g="modus">${modi.map(([m, t]) => `<option value="${m}"${(g.modus || 'aus') === m ? ' selected' : ''}>${t}</option>`).join('')}</select></td>` +
				`<td><input class="form-control form-control-sm" data-g="name" value="${esc(g.name || '')}" placeholder="GPIO ${p.pin}"></td>` +
				`<td><input class="form-check-input" type="checkbox" data-g="invertiert"${g.invertiert ? ' checked' : ''}></td></tr>`;
		}).join('') || '<tr><td colspan="4" class="text-muted">Keine Angaben vom Panel (Firmware aktualisieren).</td></tr>';
	}
	const gpioWerte = () => [...gpioBody.querySelectorAll('tr[data-pin]')].map((tr) => ({
		pin: +tr.dataset.pin,
		modus: tr.querySelector('[data-g=modus]').value,
		name: tr.querySelector('[data-g=name]').value.trim(),
		invertiert: tr.querySelector('[data-g=invertiert]').checked
	})).filter((g) => g.modus !== 'aus');

	async function senden(obj, erwarte, timeout = 4000) {
		if (!writer) throw new Error('Nicht verbunden');
		const p = erwarte ? new Promise((res, rej) => {
			const t = setTimeout(() => { warteAuf = null; rej(new Error('Keine Antwort vom Panel')); }, timeout);
			warteAuf = { typen: erwarte, res: (d) => { clearTimeout(t); res(d); } };
		}) : null;
		await writer.write(new TextEncoder().encode(JSON.stringify(obj) + '\n'));
		return p;
	}

	function zeile(z) {
		if (z.startsWith('@KW ')) {
			let d;
			try { d = JSON.parse(z.slice(4)); } catch { return; }
			if (warteAuf && warteAuf.typen.includes(d.typ)) { const w = warteAuf; warteAuf = null; w.res(d); }
		} else if (z.trim()) log(z);
	}

	async function lesen() {
		const dec = new TextDecoder();
		try {
			while (port && port.readable) {
				reader = port.readable.getReader();
				while (true) {
					const { value, done } = await reader.read();
					if (done) break;
					puffer += dec.decode(value, { stream: true });
					let i;
					while ((i = puffer.indexOf('\n')) >= 0) { zeile(puffer.slice(0, i).replace(/\r$/, '')); puffer = puffer.slice(i + 1); }
				}
				reader.releaseLock();
			}
		} catch (e) { log('Lesefehler: ' + e.message); }
	}

	async function verbinden() {
		try {
			if (!('serial' in navigator)) throw new Error('Dieser Browser kann nicht auf USB zugreifen (Chrome oder Edge verwenden).');
			port = await navigator.serial.requestPort();
			await port.open({ baudRate: 115200 });
			await port.setSignals({ dataTerminalReady: false, requestToSend: false });
			writer = port.writable.getWriter();
			lesen();
			status('verbunden …', false);
			q('verbinden', box).hidden = true;
			q('trennen', box).hidden = false;
			let info = null;
			for (let i = 0; i < 6 && !info; i++) {
				try { info = await senden({ cmd: 'info' }, ['info'], 1500); } catch { /* Panel startet evtl. noch */ }
			}
			if (!info) throw new Error('Das Panel antwortet nicht. Ist die KiraWT32-Firmware installiert (Loader)?');
			zeigeInfo(info);
			status('verbunden', true);
		} catch (e) {
			const g = q('geraet', box);
			g.hidden = false;
			g.innerHTML = `<div class="col-12 text-danger">${esc(e.message)}</div>`;
			await trennen();
		}
	}

	async function trennen() {
		try { if (reader) await reader.cancel(); } catch {}
		try { if (writer) writer.releaseLock(); } catch {}
		try { if (port) await port.close(); } catch {}
		port = reader = writer = null;
		status('nicht verbunden', false);
		q('verbinden', box).hidden = false;
		q('trennen', box).hidden = true;
	}
	konfigTrennen = async () => { if (port) await trennen(); };

	function zeigeInfo(d) {
		const g = q('geraet', box);
		const ja = (b) => (b ? '✓ verbunden' : '✗ nicht verbunden');
		g.hidden = false;
		g.innerHTML = [
			['Firmware', d.fw], ['WLAN', ja(d.wlan) + (d.ip ? ' (' + d.ip + ')' : '')], ['Home Assistant', ja(d.ha)],
			['Dashboard', d.layout ? '✓ geladen' : (d.layout_fehler || '–')], ['Update', d.ota],
			['MQTT', d.cfg && d.cfg.mqtt_aktiv ? ja(d.mqtt) : 'aus'], ['MAC', d.mac],
			['Speicher', (d.flash_mb ? d.flash_mb + ' MB Flash' : '–') + (d.psram_mb != null ? ', ' + d.psram_mb + ' MB PSRAM' : '') + (d.variante ? ' (Variante ' + d.variante + ')' : '')]
		].map(([k, v]) => `<div class="col-6 col-md-4 col-xl-3"><div class="border rounded p-2 small h-100"><span class="text-muted">${k}</span><br><strong class="text-break">${esc(v ?? '–')}</strong></div></div>`).join('');
		const c = d.cfg || {};
		for (const el of form.elements) {
			if (!el.name || !(el.name in c)) continue;
			if (el.type === 'checkbox') el.checked = !!c[el.name];
			else el.value = c[el.name];
			if (el.upd) el.upd();
		}
		const gesetzt = (f, ja, nein) => (form[f].placeholder = c[f + '_gesetzt'] ? ja : nein);
		gesetzt('wlan_passwort', 'gespeichert – leer = unverändert', 'Passwort');
		gesetzt('ha_token', 'gespeichert – leer = unverändert', 'Token einfügen');
		gesetzt('mqtt_passwort', 'gespeichert – leer = unverändert', 'Passwort');
		gpioTabelle(d.gpio_pins, c.gpio);
		form.hidden = false;
		sichtbar();
	}

	async function aktualisieren() {
		try { zeigeInfo(await senden({ cmd: 'info' }, ['info'])); } catch {}
	}

	form.addEventListener('submit', async (e) => {
		e.preventDefault();
		const cfg = {};
		for (const el of form.elements) {
			if (!el.name) continue;
			if (el.type === 'checkbox') cfg[el.name] = el.checked;
			else if (el.type === 'range' || el.type === 'number' || 'zahl' in el.dataset) cfg[el.name] = parseInt(el.value, 10) || 0;
			else cfg[el.name] = el.value.trim();
		}
		for (const f of ['wlan_passwort', 'ha_token', 'mqtt_passwort']) if (!cfg[f]) delete cfg[f];
		cfg.gpio = gpioWerte();
		try {
			const r = await senden({ cmd: 'set', cfg }, ['gespeichert']);
			form.wlan_passwort.value = form.ha_token.value = form.mqtt_passwort.value = '';
			if (r.neustart) { meldung('Gespeichert. Das Panel startet neu und verbindet sich …', 'ok'); setTimeout(aktualisieren, 9000); }
			else { meldung('Gespeichert ✓', 'ok'); setTimeout(aktualisieren, 1500); }
		} catch (err) { meldung(err.message, 'fehler'); }
	});

	const knopf = (name, fn) => { const b = q(name, box); if (b) b.onclick = fn; };
	knopf('scan', async () => {
		const b = q('scan', box);
		b.disabled = true;
		b.textContent = 'Suche …';
		try {
			const r = await senden({ cmd: 'scan' }, ['scan'], 15000);
			document.getElementById('kw-netze').innerHTML = r.netze.sort((a, c) => c.rssi - a.rssi)
				.map((n) => `<option value="${esc(n.ssid)}">${n.rssi} dBm${n.sicher ? '' : ' (offen)'}</option>`).join('');
			meldung(r.netze.length + ' Netzwerke gefunden. Ins Feld klicken zur Auswahl.', 'ok');
		} catch (err) { meldung(err.message, 'fehler'); }
		b.disabled = false;
		b.textContent = 'Suchen';
	});
	const befehl = (cmd, text, warte) => async () => {
		try { await senden({ cmd }, ['ok']); meldung(text, 'ok'); setTimeout(aktualisieren, warte); }
		catch (err) { meldung(err.message, 'fehler'); }
	};
	knopf('update', befehl('update', 'Update-Prüfung gestartet. Ist eine neue Version da, wird sie installiert.', 8000));
	knopf('layout', befehl('layout_neu', 'Dashboard wird neu geladen.', 3000));
	knopf('neustart', befehl('neustart', 'Panel startet neu …', 8000));
	knopf('reset', async () => {
		if (!confirm('Alle Einstellungen (WLAN, Home Assistant, Anzeige, MQTT, Anschlüsse) auf dem Panel löschen?')) return;
		await befehl('werksreset', 'Zurückgesetzt. Panel startet neu …', 8000)();
	});
	knopf('verbinden', verbinden);
	knopf('trennen', trennen);
	if ('serial' in navigator) navigator.serial.addEventListener('disconnect', (e) => { if (port && e.target === port) trennen(); });
})();
