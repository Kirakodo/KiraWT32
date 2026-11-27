/* KiraWT32 Loader: Einstellungen per Web Serial (USB) lesen und schreiben.
   Protokoll: JSON-Zeile senden, Antworten beginnen mit "@KW ". */
(() => {
	'use strict';
	const $ = (s) => document.querySelector(s);
	const form = $('#form');
	const logEl = $('#log');
	let port = null, reader = null, writer = null, puffer = '', warteAuf = null;

	if (!('serial' in navigator)) $('#kein-serial').hidden = false;

	// ---------- Beispiel-Layout ----------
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
	$('#beispiel').textContent = beispielText;
	$('#beispiel-kopieren').onclick = async () => {
		await navigator.clipboard.writeText(beispielText);
		$('#beispiel-kopieren').textContent = 'Kopiert ✓';
		setTimeout(() => ($('#beispiel-kopieren').textContent = 'Beispiel kopieren'), 2000);
	};
	$('#beispiel-laden').onclick = () => {
		const name = (form.panel_name.value || 'panel') + '.json';
		const a = document.createElement('a');
		a.href = URL.createObjectURL(new Blob([beispielText], { type: 'application/json' }));
		a.download = name;
		a.click();
	};

	// ---------- Anzeige ----------
	const log = (t) => {
		logEl.textContent += t + '\n';
		if (logEl.textContent.length > 40000) logEl.textContent = logEl.textContent.slice(-30000);
		logEl.scrollTop = logEl.scrollHeight;
	};
	const meldung = (t, art = '') => { const m = $('#meldung'); m.textContent = t; m.className = 'meldung ' + art; };
	const setStatus = (t, ok) => { const b = $('#verbindung'); b.textContent = t; b.className = 'badge' + (ok ? ' ok' : ''); };
	document.querySelectorAll('input[type=range]').forEach((r) => {
		const w = document.querySelector(`.wert[data-fuer="${r.name}"]`);
		const upd = () => w && (w.textContent = r.value + ' %');
		r.addEventListener('input', upd);
		r.upd = upd;
	});
	form.panel_name.addEventListener('input', () => document.querySelectorAll('.panelname').forEach((e) => (e.textContent = form.panel_name.value || 'panel')));

	// ---------- Serielle Verbindung ----------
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
			port = await navigator.serial.requestPort();
			await port.open({ baudRate: 115200 });
			await port.setSignals({ dataTerminalReady: false, requestToSend: false });
			writer = port.writable.getWriter();
			lesen();
			setStatus('verbunden …', false);
			$('#verbinden').hidden = true;
			$('#trennen').hidden = false;
			let info = null;
			for (let i = 0; i < 6 && !info; i++) {
				try { info = await senden({ cmd: 'info' }, ['info'], 1500); } catch { /* Panel startet evtl. noch */ }
			}
			if (!info) throw new Error('Das Panel antwortet nicht. Ist die KiraWT32-Firmware installiert (Schritt 1)?');
			zeigeInfo(info);
			setStatus('verbunden', true);
		} catch (e) {
			meldungOhneForm(e.message);
			await trennen();
		}
	}

	function meldungOhneForm(t) { form.hidden ? alertBox(t) : meldung(t, 'fehler'); }
	function alertBox(t) { const g = $('#geraet'); g.hidden = false; g.innerHTML = `<div><b>Fehler</b>${escapeHtml(t)}</div>`; }
	const escapeHtml = (s) => String(s).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));

	async function trennen() {
		try { if (reader) await reader.cancel(); } catch {}
		try { if (writer) writer.releaseLock(); } catch {}
		try { if (port) await port.close(); } catch {}
		port = reader = writer = null;
		setStatus('nicht verbunden', false);
		$('#verbinden').hidden = false;
		$('#trennen').hidden = true;
	}

	function zeigeInfo(d) {
		const g = $('#geraet');
		const ja = (b) => (b ? '✓ verbunden' : '✗ nicht verbunden');
		g.hidden = false;
		g.innerHTML = [
			['Firmware', d.fw], ['WLAN', ja(d.wlan) + (d.ip ? ' (' + d.ip + ')' : '')], ['Home Assistant', ja(d.ha)],
			['Layout', d.layout ? '✓ geladen' : (d.layout_fehler || '–')], ['Update', d.ota], ['MAC', d.mac]
		].map(([k, v]) => `<div>${k}<b>${escapeHtml(v ?? '–')}</b></div>`).join('');
		const c = d.cfg || {};
		for (const el of form.elements) {
			if (!el.name || !(el.name in c)) continue;
			if (el.type === 'checkbox') el.checked = !!c[el.name];
			else el.value = c[el.name];
			if (el.upd) el.upd();
		}
		form.wlan_passwort.placeholder = c.wlan_passwort_gesetzt ? 'gespeichert – leer lassen = unverändert' : 'Passwort';
		form.ha_token.placeholder = c.ha_token_gesetzt ? 'gespeichert – leer lassen = unverändert' : 'Token einfügen';
		form.panel_name.dispatchEvent(new Event('input'));
		form.hidden = false;
	}

	async function aktualisieren() {
		try { zeigeInfo(await senden({ cmd: 'info' }, ['info'])); } catch {}
	}

	// ---------- Formular ----------
	form.addEventListener('submit', async (e) => {
		e.preventDefault();
		const cfg = {};
		for (const el of form.elements) {
			if (!el.name) continue;
			if (el.type === 'checkbox') cfg[el.name] = el.checked;
			else if (el.type === 'range' || el.type === 'number' || el.name === 'ausrichtung') cfg[el.name] = parseInt(el.value, 10);
			else cfg[el.name] = el.value.trim();
		}
		try {
			const r = await senden({ cmd: 'set', cfg }, ['gespeichert']);
			form.wlan_passwort.value = form.ha_token.value = '';
			if (r.neustart) {
				meldung('Gespeichert. Das Panel startet neu und verbindet sich …', 'ok');
				setTimeout(aktualisieren, 9000);
			} else {
				meldung('Gespeichert ✓', 'ok');
				aktualisieren();
			}
		} catch (err) { meldung(err.message, 'fehler'); }
	});

	$('#scan').onclick = async () => {
		$('#scan').disabled = true;
		$('#scan').textContent = 'Suche …';
		try {
			const r = await senden({ cmd: 'scan' }, ['scan'], 15000);
			$('#netze').innerHTML = r.netze.sort((a, b) => b.rssi - a.rssi)
				.map((n) => `<option value="${escapeHtml(n.ssid)}">${n.rssi} dBm${n.sicher ? '' : ' (offen)'}</option>`).join('');
			meldung(r.netze.length + ' Netzwerke gefunden – Feld anklicken zur Auswahl.', 'ok');
		} catch (err) { meldung(err.message, 'fehler'); }
		$('#scan').disabled = false;
		$('#scan').textContent = 'Suchen';
	};
	$('#update').onclick = async () => {
		try { await senden({ cmd: 'update' }, ['ok']); meldung('Update-Prüfung gestartet. Ist eine neue Version da, wird sie installiert.', 'ok'); setTimeout(aktualisieren, 8000); }
		catch (err) { meldung(err.message, 'fehler'); }
	};
	$('#layout').onclick = async () => {
		try { await senden({ cmd: 'layout_neu' }, ['ok']); meldung('Layout wird neu geladen.', 'ok'); setTimeout(aktualisieren, 3000); }
		catch (err) { meldung(err.message, 'fehler'); }
	};
	$('#neustart').onclick = async () => {
		try { await senden({ cmd: 'neustart' }, ['ok']); meldung('Panel startet neu …', 'ok'); setTimeout(aktualisieren, 8000); }
		catch (err) { meldung(err.message, 'fehler'); }
	};
	$('#reset').onclick = async () => {
		if (!confirm('Alle Einstellungen (WLAN, Home Assistant, Anzeige) auf dem Panel löschen?')) return;
		try { await senden({ cmd: 'werksreset' }, ['ok']); meldung('Zurückgesetzt. Panel startet neu …', 'ok'); setTimeout(aktualisieren, 8000); }
		catch (err) { meldung(err.message, 'fehler'); }
	};
	$('#verbinden').onclick = verbinden;
	$('#trennen').onclick = trennen;
	if ('serial' in navigator) navigator.serial.addEventListener('disconnect', () => trennen());
})();
