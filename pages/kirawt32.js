/* KiraWT32 – Skript für die KeyLink-Bereiche Loader, Konfigurator und Layout.
   Konfigurator: Einstellungen per Web Serial (USB). Protokoll: JSON-Zeile senden, Antworten beginnen mit "@KW ". */
(() => {
	'use strict';
	if (window.__kirawt32) return;
	window.__kirawt32 = true;

	const q = (n, root = document) => root.querySelector(`[data-kw="${n}"]`);
	const esc = (s) => String(s).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));

	const BASIS = new URL('.', document.currentScript ? document.currentScript.src : 'https://kirakodo.github.io/KiraWT32/').href;
	const vEl = q('version');
	if (vEl) fetch(BASIS + 'firmware/manifest.json', { cache: 'no-store' })
		.then((r) => r.json()).then((m) => (vEl.textContent = m.version)).catch(() => (vEl.textContent = 'unbekannt'));

	if (!('serial' in navigator)) document.querySelectorAll('[data-kw-kein-serial]').forEach((e) => (e.hidden = false));

	let panelName = 'panel';
	const setPanelName = (n) => {
		panelName = n || 'panel';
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

	// ---------------- Konfigurator ----------------
	const box = document.getElementById('kw-konfigurator');
	if (!box) return;
	const form = q('form', box);
	const logEl = q('log', box);
	let port = null, reader = null, writer = null, puffer = '', warteAuf = null;

	const log = (t) => {
		logEl.textContent += t + '\n';
		if (logEl.textContent.length > 40000) logEl.textContent = logEl.textContent.slice(-30000);
		logEl.scrollTop = logEl.scrollHeight;
	};
	const meldung = (t, art = '') => { const m = q('meldung', box); m.textContent = t; m.className = 'kw-meldung ' + art; };
	const status = (t, ok) => { const b = q('status', box); b.textContent = t; b.className = 'kw-badge' + (ok ? ' is-ok' : ''); };
	form.querySelectorAll('input[type=range]').forEach((r) => {
		const w = form.querySelector(`.kw-wert[data-fuer="${r.name}"]`);
		r.upd = () => w && (w.textContent = r.value + ' %');
		r.addEventListener('input', r.upd);
	});
	form.panel_name.addEventListener('input', () => setPanelName(form.panel_name.value));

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
			g.innerHTML = `<div>Fehler<b>${esc(e.message)}</b></div>`;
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

	function zeigeInfo(d) {
		const g = q('geraet', box);
		const ja = (b) => (b ? '✓ verbunden' : '✗ nicht verbunden');
		g.hidden = false;
		g.innerHTML = [
			['Firmware', d.fw], ['WLAN', ja(d.wlan) + (d.ip ? ' (' + d.ip + ')' : '')], ['Home Assistant', ja(d.ha)],
			['Layout', d.layout ? '✓ geladen' : (d.layout_fehler || '–')], ['Update', d.ota], ['MAC', d.mac]
		].map(([k, v]) => `<div>${k}<b>${esc(v ?? '–')}</b></div>`).join('');
		const c = d.cfg || {};
		for (const el of form.elements) {
			if (!el.name || !(el.name in c)) continue;
			if (el.type === 'checkbox') el.checked = !!c[el.name];
			else el.value = c[el.name];
			if (el.upd) el.upd();
		}
		form.wlan_passwort.placeholder = c.wlan_passwort_gesetzt ? 'gespeichert – leer lassen = unverändert' : 'Passwort';
		form.ha_token.placeholder = c.ha_token_gesetzt ? 'gespeichert – leer lassen = unverändert' : 'Token einfügen';
		setPanelName(form.panel_name.value);
		form.hidden = false;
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
			else if (el.type === 'range' || el.type === 'number' || el.name === 'ausrichtung') cfg[el.name] = parseInt(el.value, 10);
			else cfg[el.name] = el.value.trim();
		}
		try {
			const r = await senden({ cmd: 'set', cfg }, ['gespeichert']);
			form.wlan_passwort.value = form.ha_token.value = '';
			if (r.neustart) { meldung('Gespeichert. Das Panel startet neu und verbindet sich …', 'ok'); setTimeout(aktualisieren, 9000); }
			else { meldung('Gespeichert ✓', 'ok'); aktualisieren(); }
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
			meldung(r.netze.length + ' Netzwerke gefunden – ins Feld klicken zur Auswahl.', 'ok');
		} catch (err) { meldung(err.message, 'fehler'); }
		b.disabled = false;
		b.textContent = 'Suchen';
	});
	const befehl = (cmd, text, warte) => async () => {
		try { await senden({ cmd }, ['ok']); meldung(text, 'ok'); setTimeout(aktualisieren, warte); }
		catch (err) { meldung(err.message, 'fehler'); }
	};
	knopf('update', befehl('update', 'Update-Prüfung gestartet. Ist eine neue Version da, wird sie installiert.', 8000));
	knopf('layout', befehl('layout_neu', 'Layout wird neu geladen.', 3000));
	knopf('neustart', befehl('neustart', 'Panel startet neu …', 8000));
	knopf('reset', async () => {
		if (!confirm('Alle Einstellungen (WLAN, Home Assistant, Anzeige) auf dem Panel löschen?')) return;
		await befehl('werksreset', 'Zurückgesetzt. Panel startet neu …', 8000)();
	});
	knopf('verbinden', verbinden);
	knopf('trennen', trennen);
	if ('serial' in navigator) navigator.serial.addEventListener('disconnect', () => trennen());
})();
