/* KiraWT32 – Skript für die KeyLink-Bereiche Loader, Konfigurator und Layout.
   Konfigurator: Einstellungen per Web Serial (USB). Protokoll: JSON-Zeile senden, Antworten beginnen mit "@KW ". */
(() => {
	'use strict';
	if (window.__kirawt32) return;
	window.__kirawt32 = true;

	const q = (n, root = document) => root.querySelector(`[data-kw="${n}"]`);
	const esc = (s) => String(s).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));

	// Auf devsven.de läuft alles über firmware.php?datei=… (gleiche Domain), sonst direkt aus dem Ordner des Skripts
	const quelle = document.currentScript ? document.currentScript.src : 'https://kirakodo.github.io/KiraWT32/';
	const BASIS = quelle.includes('?datei=') ? quelle.slice(0, quelle.indexOf('?datei=') + 7) : new URL('.', quelle).href;
	const FW = BASIS + 'firmware/';
	// Der Webserver lehnt mehrere gleichzeitige Abrufe manchmal kurz ab (503): dann bis zu 6-mal wiederholen
	const pause = (ms) => new Promise((r) => setTimeout(r, ms));
	const hole = async (url, opt) => {
		for (let n = 1; ; n++) {
			let r = null, fehler = null;
			try { r = await fetch(url, opt); } catch (e) { fehler = e; }
			if (r && ![502, 503, 504].includes(r.status)) return r;
			if (n >= 6) { if (r) return r; throw fehler; }
			await pause(400 * n);
		}
	};
	const modul = async (url) => {
		for (let n = 1; ; n++) {
			try { return await import(url + (n > 1 && url.includes('?') ? '&n=' + n : '')); } catch (e) { if (n >= 6) throw e; await pause(400 * n); }
		}
	};
	window.kwHole = hole;  // für den Designer (designer.js)
	const manifest = () => hole(FW + 'manifest.json', { cache: 'no-store' }).then((r) => r.json());
	const vEl = q('version');
	if (vEl) manifest().then((m) => (vEl.textContent = m.version)).catch(() => (vEl.textContent = 'unbekannt'));

	if (!('serial' in navigator)) document.querySelectorAll('[data-kw-kein-serial]').forEach((e) => (e.hidden = false));

	let panelName = 'kirawt32-panel1';
	const setPanelName = (n) => {
		panelName = n || 'kirawt32-panel1';
		document.querySelectorAll('[data-kw-panelname]').forEach((e) => (e.textContent = panelName));
	};

	// Kopier-Knöpfe für Beispiele (data-kw-kopiere="id des pre")
	document.querySelectorAll('[data-kw-kopiere]').forEach((b) => {
		b.onclick = async () => {
			const el = document.getElementById(b.dataset.kwKopiere);
			if (!el) return;
			await navigator.clipboard.writeText(el.textContent);
			const alt = b.innerHTML;
			b.textContent = 'Kopiert ✓';
			setTimeout(() => (b.innerHTML = alt), 2000);
		};
	});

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

	// ---------------- Verbindung zur Firmware: USB (Web Serial) oder WLAN (Brückenfenster) ----------------
	// WLAN: Eine https-Seite darf das Panel nicht direkt per http ansprechen. Deshalb öffnet sie
	// http://<panel>/ als kleines Fenster; das reicht Befehle per postMessage an das Panel weiter.
	const S = {
		port: null, reader: null, writer: null, puffer: '', warteAuf: null, log: () => {}, beimTrennen: [],
		art: '', fenster: null, adresse: '', kennwort: '', nr: 0, offeneAnfragen: {}, beimVerbinden: [], panel: null,
		// alle Karten der Seite teilen sich die Verbindung: nach dem Verbinden alle benachrichtigen
		verbunden(info) { this.panel = info; this.beimVerbinden.forEach((f) => { try { f(info); } catch (e) { console.error(e); } }); },
		beschreibung() {
			const n = (this.panel && this.panel.cfg && this.panel.cfg.panel_name) || 'Panel';
			return 'Verbunden mit ' + n + (this.art === 'wlan' ? ' per WLAN (' + this.adresse + ')' : ' per USB');
		},
		offen() { return this.art === 'wlan' ? !!(this.fenster && !this.fenster.closed) : !!this.writer; },
		async oeffnen(vorhandenerPort) {
			if (this.art === 'wlan' && this.offen()) return;
			if (!('serial' in navigator)) throw new Error('Dieser Browser kann nicht auf USB zugreifen (Chrome oder Edge verwenden) – oder per WLAN verbinden.');
			if (this.writer) return;
			this.zu = false;
			this.port = vorhandenerPort || await navigator.serial.requestPort();
			if (!this.port.readable) await this.port.open({ baudRate: 115200 });
			await this.port.setSignals({ dataTerminalReady: false, requestToSend: false });
			this.writer = this.port.writable.getWriter();
			this.art = 'usb';
			this.lesen();
		},
		// WLAN: adresse = IP oder Name (z. B. 192.168.1.50 oder kirawt32-panel1.local)
		wlanOeffnen(adresse, kennwort = '') {
			adresse = String(adresse || '').trim().replace(/^https?:\/\//, '').replace(/\/.*$/, '');
			if (!adresse) return Promise.reject(new Error('Bitte die Adresse des Panels eingeben (IP oder Name).'));
			this.adresse = adresse;
			this.kennwort = kennwort;
			try { localStorage.setItem('kw-wlan-adresse', adresse); } catch {}
			if (this.fenster && !this.fenster.closed) this.fenster.close();
			const f = window.open('http://' + adresse + '/', 'kirawt32-bruecke', 'width=420,height=260');
			if (!f) return Promise.reject(new Error('Das Verbindungsfenster wurde blockiert. Bitte Pop-ups für diese Seite erlauben.'));
			this.fenster = f;
			this.art = 'wlan';
			return new Promise((res, rej) => {
				const t = setTimeout(() => rej(new Error('Panel unter ' + adresse + ' nicht erreichbar. Gleiches WLAN? Adresse richtig? (Die Adresse zeigt der Konfigurator bei USB-Verbindung unter „WLAN“.)')), 12000);
				this.wlanBereit = (d) => { clearTimeout(t); if (!d.zugriff) rej(new Error('Der WLAN-Zugriff ist auf dem Panel ausgeschaltet (Konfigurator per USB → Funktionen).')); else res(d); };
				this.wlanUeberwachen();
			});
		},
		wlanUeberwachen() {
			clearInterval(this.wlanUhr);
			this.wlanUhr = setInterval(() => { if (this.art === 'wlan' && (!this.fenster || this.fenster.closed)) this.schliessen(); }, 1500);
		},
		nachricht(ev) {
			if (!this.fenster || ev.source !== this.fenster) return;
			const d = ev.data || {};
			if (d.kw === 'bereit' && this.wlanBereit) { const f = this.wlanBereit; this.wlanBereit = null; f(d); }
			if (d.kw === 'antwort' && this.offeneAnfragen[d.id]) { const a = this.offeneAnfragen[d.id]; delete this.offeneAnfragen[d.id]; a(d); }
		},
		async schliessen() {
			if (this.schliesst) return;  // doppelt geklickt
			this.schliesst = true;
			this.zu = true;
			try { await this.trennenIntern(); } finally { this.schliesst = false; }
		},
		async trennenIntern() {
			const war = !!this.port || this.art === 'wlan';
			if (this.art === 'wlan') {
				clearInterval(this.wlanUhr);
				const offen = this.offeneAnfragen; this.offeneAnfragen = {};
				Object.values(offen).forEach((a) => { try { a({ fehler: 'Verbindung getrennt' }); } catch {} });
				this.wlanBereit = null;
				try { if (this.fenster && !this.fenster.closed) this.fenster.close(); } catch {}
				this.fenster = null;
			}
			try { if (this.reader) await this.reader.cancel(); } catch {}
			try { if (this.writer) this.writer.releaseLock(); } catch {}
			try { if (this.port) await this.port.close(); } catch {}
			this.port = this.reader = this.writer = null;
			this.art = '';
			this.panel = null;
			this.puffer = '';
			if (war) this.beimTrennen.forEach((f) => { try { f(); } catch (e) { console.error(e); } });
		},
		async senden(obj, erwarte, timeout = 4000) {
			if (this.art === 'wlan') return this.wlanSenden(obj, erwarte, Math.max(timeout, 8000));
			if (!this.writer) throw new Error('Nicht verbunden');
			const p = erwarte ? new Promise((res, rej) => {
				const t = setTimeout(() => { this.warteAuf = null; rej(new Error('Keine Antwort vom Panel')); }, timeout);
				this.warteAuf = { typen: erwarte, res: (d) => { clearTimeout(t); res(d); }, rej: (e) => { clearTimeout(t); rej(e); } };
			}) : null;
			await this.writer.write(new TextEncoder().encode(JSON.stringify(obj) + '\n'));
			return p;
		},
		wlanSenden(obj, erwarte, timeout) {
			if (!this.offen()) return Promise.reject(new Error('Nicht verbunden'));
			const id = ++this.nr;
			const p = new Promise((res, rej) => {
				const t = setTimeout(() => { delete this.offeneAnfragen[id]; rej(new Error('Keine Antwort vom Panel (WLAN)')); }, timeout);
				this.offeneAnfragen[id] = (a) => {
					clearTimeout(t);
					if (a.fehler) return rej(new Error('WLAN-Verbindung: ' + a.fehler));
					const d = a.daten || {};
					if (d.typ === 'fehler') { const e = new Error(d.text || 'Fehler'); e.kennwortFalsch = !!d.kennwort_falsch; return rej(e); }
					res(d);
				};
			});
			this.fenster.postMessage({ kw: 'befehl', id, befehl: { ...obj, kennwort: this.kennwort } }, 'http://' + this.adresse);
			return erwarte ? p : (p.catch(() => {}), Promise.resolve());
		},
		async info() {  // wartet, bis die Firmware antwortet (startet evtl. gerade)
			if (this.art === 'wlan') return this.senden({ cmd: 'info' }, ['info']);
			for (let i = 0; i < 6; i++) {
				try { return await this.senden({ cmd: 'info' }, ['info'], 1500); } catch { /* nochmal */ }
			}
			throw new Error('Das Panel antwortet nicht. Ist die KiraWT32-Firmware installiert?');
		},
		zeile(z) {
			if (z.startsWith('@KW ')) {
				let d;
				try { d = JSON.parse(z.slice(4)); } catch { return; }
				if (this.warteAuf && this.warteAuf.typen.includes(d.typ)) { const w = this.warteAuf; this.warteAuf = null; w.res(d); }
				else if (this.warteAuf && d.typ === 'fehler') { const w = this.warteAuf; this.warteAuf = null; w.rej(new Error(d.text || 'Fehler')); }
			} else if (z.trim()) this.log(z);
		},
		async lesen() {
			// Ein Leser pro Verbindung. Nach dem Trennen NICHT neu anfangen (sonst Endlosschleife, Seite hängt).
			const dec = new TextDecoder();
			const port = this.port;
			while (!this.zu && port === this.port && port && port.readable) {
				const reader = port.readable.getReader();
				this.reader = reader;
				try {
					while (true) {
						const { value, done } = await reader.read();
						if (done) break;
						this.puffer += dec.decode(value, { stream: true });
						let i;
						while ((i = this.puffer.indexOf('\n')) >= 0) { this.zeile(this.puffer.slice(0, i).replace(/\r$/, '')); this.puffer = this.puffer.slice(i + 1); }
					}
				} catch (e) { if (!this.zu) this.log('Lesefehler: ' + e.message); }
				finally { try { reader.releaseLock(); } catch {} }
				if (this.zu) break;
				await new Promise((r) => setTimeout(r, 100));  // kurz warten, bevor neu gelesen wird
			}
		}
	};
	window.addEventListener('message', (ev) => S.nachricht(ev));
	window.addEventListener('pagehide', () => { try { if (S.fenster && !S.fenster.closed) S.fenster.close(); } catch {} });
	// Verbindungsleiste: bleibt beim Scrollen oben sichtbar, „Trennen“ deutlich
	window.kwLeiste = (leiste, trennKnopf) => {
		if (leiste) Object.assign(leiste.style, { position: 'sticky', top: '0', zIndex: '20', background: 'var(--bs-body-bg, #fff)', padding: '.5rem 0', borderBottom: '1px solid var(--bs-border-color, #ddd)' });
		if (trennKnopf) { trennKnopf.className = 'btn btn-danger btn-sm'; trennKnopf.innerHTML = '<i class="fas fa-unlink"></i> Verbindung trennen'; }
	};
	window.kwSeriell = S;  // für den Designer (designer.js)
	// WLAN-Verbindung mit Abfrage des Kennworts, falls das Panel eines verlangt
	async function wlanVerbinden(adresse) {
		let kennwort = '';
		try { kennwort = sessionStorage.getItem('kw-wlan-kennwort-' + adresse) || ''; } catch {}
		const d = await S.wlanOeffnen(adresse, kennwort);
		if (d.kennwort) {
			for (let i = 0; i < 3; i++) {
				try { const inf = await S.info(); try { sessionStorage.setItem('kw-wlan-kennwort-' + adresse, S.kennwort); } catch {} return inf; }
				catch (e) {
					if (!e.kennwortFalsch) throw e;
					const k = prompt('WLAN-Kennwort des Panels „' + (d.panel || adresse) + '“:');
					if (k == null) throw new Error('Abgebrochen');
					S.kennwort = k;
				}
			}
			throw new Error('Falsches WLAN-Kennwort.');
		}
		return S.info();
	}
	window.kwWlanVerbinden = wlanVerbinden;
	const letzteAdresse = () => { try { return localStorage.getItem('kw-wlan-adresse') || ''; } catch { return ''; } };
	window.kwLetzteAdresse = letzteAdresse;
	if ('serial' in navigator) navigator.serial.addEventListener('disconnect', (e) => { if (S.port && e.target === S.port) S.schliessen(); });

	// Backup: alle Einstellungen (mit Passwörtern und Token) als Datei, und wieder einspielen
	async function mitPanel(fn) {
		const selbst = !S.offen();
		await S.oeffnen();
		try { await S.info(); return await fn(); } finally { if (selbst) await S.schliessen(); }
	}
	async function backupSpeichern(meld) {
		try {
			const b = await mitPanel(() => S.senden({ cmd: 'backup' }, ['backup'], 5000));
			const datei = { kirawt32_backup: 1, erstellt: new Date().toISOString(), firmware: b.fw, mac: b.mac, cfg: b.cfg };
			const a = document.createElement('a');
			a.href = URL.createObjectURL(new Blob([JSON.stringify(datei, null, 2)], { type: 'application/json' }));
			a.download = 'kirawt32-backup-' + (b.cfg.panel_name || 'panel') + '-' + new Date().toISOString().slice(0, 10) + '.json';
			a.click();
			meld('Backup gespeichert ✓ Die Datei enthält WLAN-Passwort und Token, bitte sicher aufbewahren.', 'ok');
		} catch (e) { if (e.name !== 'NotFoundError') meld('Backup fehlgeschlagen: ' + e.message, 'fehler'); }
	}
	async function backupEinspielen(file, meld) {
		try {
			const d = JSON.parse(await file.text());
			if (!d || d.kirawt32_backup !== 1 || typeof d.cfg !== 'object') throw new Error('Keine KiraWT32-Backup-Datei.');
			if (!confirm('Backup vom ' + (d.erstellt || '?').slice(0, 10) + ' (Panel „' + (d.cfg.panel_name || '?') + '“) auf das verbundene Panel spielen? Die aktuellen Einstellungen werden ersetzt.')) return;
			const cfg = { ...d.cfg };
			for (const k of Object.keys(cfg)) if (k.endsWith('_gesetzt')) delete cfg[k];
			await mitPanel(async () => {
				const r = await S.senden({ cmd: 'set', cfg }, ['gespeichert'], 5000);
				if (!r.neustart) await S.senden({ cmd: 'neustart' }, ['ok']).catch(() => {});
			});
			meld('Backup eingespielt ✓ Das Panel startet neu.', 'ok');
		} catch (e) { if (e.name !== 'NotFoundError') meld('Einspielen fehlgeschlagen: ' + e.message, 'fehler'); }
	}

	// ---------------- Loader: eigener Installer (esptool-js) ----------------
	// Konfigurator gibt den USB-Anschluss frei, bevor installiert wird (wird unten gesetzt)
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
		let basis = FW, neueste = null;  // basis = Ordner der gewählten Version
		const vergleich = (a, b) => { const x = String(a).split('.').map(Number), y = String(b).split('.').map(Number); for (let i = 0; i < 3; i++) if ((x[i] || 0) !== (y[i] || 0)) return (x[i] || 0) - (y[i] || 0); return 0; };

		// Versionsauswahl und eigene Firmware: Bedienelemente werden hier eingefügt (keine Änderung an Loader.php nötig)
		const geprueftBox = el('geprueft');
		const varRow = el('variante').closest ? el('variante').closest('.row') : null;
		const wahl = document.createElement('div');
		wahl.innerHTML = `<div class="row g-2 align-items-end mb-2">
			<div class="col-sm-6 col-lg-4"><label class="form-label fw-semibold" for="kw-version">Version</label>
			<select class="form-select" id="kw-version" data-kw="version-wahl"></select></div>
			<div class="col-sm-6 col-lg-8 small text-muted" data-kw="version-hinweis"></div></div>
			<div class="border rounded p-3 mb-3" data-kw="eigen-box" hidden>
			<div class="fw-semibold mb-1">Eigene Firmware-Datei (.bin)</div>
			<p class="small text-muted mb-2">Z. B. Tasmota, ESPHome, openHASP oder ein eigener Build. Wird ohne Prüfung geschrieben – nur Dateien für den ESP32 (WT32-SC01) verwenden. Zurück zu KiraWT32 geht jederzeit mit „Einstellungen löschen“.</p>
			<input type="file" class="form-control mb-2" accept=".bin,application/octet-stream" data-kw="eigen-datei">
			<div class="row g-2 align-items-end"><div class="col-sm-6 col-lg-4"><label class="form-label" for="kw-adresse">Startadresse</label>
			<select class="form-select" id="kw-adresse" data-kw="eigen-adresse">
			<option value="auto">automatisch erkennen</option>
			<option value="0">0x0 – Komplettes Abbild (factory/full)</option>
			<option value="65536">0x10000 – Nur App (ota/firmware.bin)</option>
			<option value="4096">0x1000 – Bootloader</option></select></div>
			<div class="col-sm-6 col-lg-8 small" data-kw="eigen-info"></div></div></div>`;
		const scanRow = q('scan', lbox);
		if (geprueftBox && scanRow && scanRow.parentElement === geprueftBox) scanRow.after(wahl);
		else if (geprueftBox && varRow) varRow.before(wahl);
		const vWahl = q('version-wahl', wahl), vHinweis = q('version-hinweis', wahl), eigenBox = q('eigen-box', wahl),
			eigenDatei = q('eigen-datei', wahl), eigenAdr = q('eigen-adresse', wahl), eigenInfo = q('eigen-info', wahl);
		const artBox = lbox.querySelector('input[name="kw-betriebsart"]') ? lbox.querySelector('input[name="kw-betriebsart"]').closest('.row') : null;
		const istEigen = () => vWahl.value === 'eigen';
		let eigenDaten = null;
		const erkannteAdresse = (d) => {
			if (!d || d.length < 0x1001) return 0x10000;
			if (d[0] === 0xe9 && d.length < 0x1000 * 16) return 0x1000;  // nur Bootloader (klein)
			if (d[0] === 0xe9) return 0x10000;                              // App-Abbild
			if (d[0x1000] === 0xe9) return 0;                                // Komplettabbild mit Bootloader bei 0x1000
			return 0x10000;
		};
		const eigenZeigen = () => {
			if (!eigenDaten) { eigenInfo.textContent = ''; return; }
			const auto = erkannteAdresse(eigenDaten);
			const adr = eigenAdr.value === 'auto' ? auto : +eigenAdr.value;
			const zuGross = flashMb && adr + eigenDaten.length > flashMb * 1024 * 1024;
			eigenInfo.innerHTML = esc(eigenDatei.files[0].name) + ' · ' + Math.round(eigenDaten.length / 1024) + ' KB · schreibt ab <strong>0x' + adr.toString(16) + '</strong>' +
				(eigenAdr.value === 'auto' ? ' (erkannt)' : '') +
				(eigenDaten[0] !== 0xe9 && eigenDaten[0x1000] !== 0xe9 ? '<br><span class="text-danger">Sieht nicht wie eine ESP32-Firmware aus.</span>' : '') +
				(zuGross ? '<br><span class="text-danger">Datei passt nicht in den Flash (' + flashMb + ' MB).</span>' : '') +
				(adr === 0x10000 ? '<br><span class="text-muted">Nur App: Bootloader und Partitionen bleiben. Passt nur, wenn die Partitionen zur Datei passen – sonst lieber ein Komplettabbild nehmen.</span>' : '');
		};
		eigenDatei.onchange = async () => { eigenDaten = eigenDatei.files[0] ? new Uint8Array(await eigenDatei.files[0].arrayBuffer()) : null; eigenZeigen(); };
		eigenAdr.onchange = eigenZeigen;
		function variantenFuellen() {
			// größte Variante, die in den Flash passt
			const passend = varianten().filter((v) => !flashMb || v.flash_mb <= flashMb).sort((x, y) => y.flash_mb - x.flash_mb);
			const sel = el('variante');
			sel.innerHTML = varianten().map((v) => `<option value="${v.id}"${flashMb && v.flash_mb > flashMb ? ' disabled' : ''}>${esc(v.name)}${passend[0] && passend[0].id === v.id ? ' (empfohlen)' : ''}</option>`).join('');
			empfohlen = passend[0] ? passend[0].id : null;
			if (empfohlen) sel.value = empfohlen;
			return passend[0];
		}
		async function versionenFuellen() {
			let liste = [];
			try { liste = await hole(FW + 'versionen.json', { cache: 'no-store' }).then((r) => (r.ok ? r.json() : [])); } catch {}
			neueste = m.version;
			if (!liste.some((x) => x.version === m.version)) liste.unshift({ version: m.version });
			vWahl.innerHTML = liste.map((x) => `<option value="${esc(x.version)}">${esc(x.version)}${x.version === neueste ? ' (neueste)' : ''}${x.datum ? ' · ' + esc(x.datum.split('-').reverse().join('.')) : ''}</option>`).join('') +
				'<option value="eigen">Eigene Datei (.bin) hochladen …</option>';
			vWahl.value = neueste;
			basis = FW;
			versionAnzeigen();
		}
		function versionAnzeigen() {
			const eigen = istEigen();
			eigenBox.hidden = !eigen;
			if (varRow) varRow.hidden = eigen;
			const ohneArt = eigen || (m && vergleich(m.version, '0.7.0') < 0);
			if (artBox) [artBox.previousElementSibling, artBox, artBox.nextElementSibling].forEach((x) => { if (x && x !== wahl) x.hidden = ohneArt; });
			if (eigen) { vHinweis.textContent = 'Fremde Firmware: Betriebsart und Konfigurator gelten dann nicht.'; eigenZeigen(); return; }
			vHinweis.textContent = m.version === neueste ? '' : vergleich(m.version, neueste) < 0
				? 'Ältere Version. Wenn das Panel danach nicht richtig startet: nochmal mit „Einstellungen löschen“ installieren.' + (vergleich(m.version, '0.7.0') < 0 ? ' Diese Version kennt nur den Home-Assistant-Betrieb.' : '') + ' Achtung: Mit „Updates automatisch“ holt sich das Panel später wieder die neueste Version.'
				: '';
		}
		vWahl.onchange = async () => {
			if (istEigen()) { versionAnzeigen(); return; }
			const ver = vWahl.value;
			basis = ver === neueste ? FW : FW + 'v/' + ver + '/';
			try {
				vWahl.disabled = true;
				m = await hole(basis + 'manifest.json', { cache: 'no-store' }).then((r) => { if (!r.ok) throw new Error('Version ' + ver + ' nicht gefunden'); return r.json(); });
				variantenFuellen();
				zeige('Version ' + m.version + ' ausgewählt.', 0);
			} catch (e) { fehler(e); }
			vWahl.disabled = false;
			versionAnzeigen();
		};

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
				await S.schliessen();
				port = await navigator.serial.requestPort();
				zeige('Prüfe das Gerät …', 0);
				const [{ ESPLoader, Transport }, man] = [await modul(BASIS + 'esptool/esptool.js'), await manifest()];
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
				const passend = [variantenFuellen()];
				await versionenFuellen();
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
				if (istEigen()) {  // fremde/eigene Firmware: eine Datei, ohne Betriebsart
					if (!eigenDaten) throw new Error('Bitte zuerst eine .bin-Datei wählen.');
					const adr = eigenAdr.value === 'auto' ? erkannteAdresse(eigenDaten) : +eigenAdr.value;
					if (flashMb && adr + eigenDaten.length > flashMb * 1024 * 1024) throw new Error('Die Datei passt nicht in den Flash.');
					const loeschen = el('loeschen').checked;
					const name = eigenDatei.files[0].name;
					zeige((loeschen ? 'Lösche Speicher und installiere ' : 'Installiere ') + name + ' …', 0);
					await loader.writeFlash({
						fileArray: [{ data: eigenDaten, address: adr }], flashSize: 'keep', flashMode: 'keep', flashFreq: 'keep',
						eraseAll: loeschen, compress: true,
						reportProgress: (i, geschrieben, total) => zeige('Installiere ' + name + ' …', 100 * geschrieben / total)
					});
					await loader.after('hard_reset');
					zeige('Fertig ✓ ' + name + ' ist ab 0x' + adr.toString(16) + ' installiert. Das Panel startet neu.', 100, 'ok');
					knopf.disabled = el('abbrechen').disabled = false;
					await schliessen();
					return;
				}
				const v = varianten().find((x) => x.id === (el('variante').value || empfohlen)) || varianten()[0];
				const loeschen = el('loeschen').checked;
				const teile = loeschen ? [v.komplett] : v.teile;
				zeige('Lade Firmware ' + m.version + ' (' + v.name + ') …', 0);
				const dateien = [];
				for (const t of teile) {  // nacheinander, siehe hole()
					const r = await hole(basis + t.datei, { cache: 'no-store' });
					if (!r.ok) throw new Error('Datei ' + t.datei + ' nicht gefunden (' + r.status + ')');
					dateien.push({ data: new Uint8Array(await r.arrayBuffer()), address: t.adresse });
				}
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
				// Betriebsart setzen (gleiche Firmware, nur Einstellung „modus“)
				const artEl = lbox.querySelector('input[name="kw-betriebsart"]:checked');
				const art = artEl && vergleich(m.version, '0.7.0') >= 0 ? artEl.value : '';
				let artText = '';
				if (art) {
					zeige('Installiert. Stelle Betriebsart „' + (art === 'ha' ? 'Home Assistant' : 'Standard (ohne HA)') + '“ ein …', 100);
					const p = port;
					try { await transport.disconnect(); } catch {}
					transport = loader = null;
					try {
						await new Promise((r) => setTimeout(r, 2500));
						await S.oeffnen(p);
						const inf = await S.info();
						if (inf.modus !== art) await S.senden({ cmd: 'set', cfg: { modus: art } }, ['gespeichert'], 5000);
						artText = art === 'ha' ? ' Betriebsart: Home Assistant.' : ' Betriebsart: Standard (ohne HA) – Design im Designer erstellen.';
					} catch (e) {
						artText = ' Betriebsart konnte nicht gesetzt werden (' + e.message + '), bitte im Konfigurator wählen.';
					}
					await S.schliessen();
					port = null;
				}
				zeige('Fertig ✓ Version ' + m.version + ' (' + v.name + ') ist installiert.' + artText + ' Weiter bei „Panel einrichten“.', 100, 'ok');
			} catch (e) { fehler(e); }
			knopf.disabled = el('abbrechen').disabled = false;
			await schliessen();
		};
		const lMeld = (t, art) => zeige(t, null, art);
		const lDatei = q('backup-datei', lbox);
		if (q('backup', lbox)) el('backup').onclick = async () => { await schliessen(); backupSpeichern(lMeld); };
		if (q('restore', lbox)) el('restore').onclick = () => lDatei.click();
		if (lDatei) lDatei.onchange = async () => { await schliessen(); if (lDatei.files[0]) await backupEinspielen(lDatei.files[0], lMeld); lDatei.value = ''; };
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
	const modus = () => (form.modus && form.modus.value === 'standard' ? 'standard' : 'ha');
	const sichtbar = () => {
		document.querySelectorAll('#kw-konfigurator [data-kw-nur]').forEach((el) => (el.hidden = el.dataset.kwNur !== modus()));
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
	// MQTT einschalten: Broker und Port sinnvoll vorbelegen (Broker = Rechner von Home Assistant)
	form.mqtt_aktiv && form.mqtt_aktiv.addEventListener('change', () => {
		if (!form.mqtt_aktiv.checked) return;
		if (!form.mqtt_host.value.trim()) {
			try { form.mqtt_host.value = new URL(form.ha_url.value.trim()).hostname; } catch { /* keine gültige HA-Adresse */ }
		}
		if (!form.mqtt_port.value || form.mqtt_port.value === '0') form.mqtt_port.value = 1883;
	});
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

	const adrFeld = q('wlan-adresse', box);
	if (adrFeld && !adrFeld.value) adrFeld.value = letzteAdresse();
	async function verbinden(perWlan) {
		try {
			if (S.offen()) await S.schliessen();
			let info;
			if (perWlan === true) {
				status('verbinde per WLAN …', false);
				info = await wlanVerbinden(adrFeld.value);
			} else {
				if (!('serial' in navigator)) throw new Error('Dieser Browser kann nicht auf USB zugreifen (Chrome oder Edge verwenden) – oder per WLAN verbinden.');
				await S.oeffnen();
				status('verbunden …', false);
				info = await S.info();
			}
			S.verbunden(info);
			wlanSuchen();
		} catch (e) {
			const g = q('geraet', box);
			g.hidden = false;
			g.innerHTML = `<div class="col-12 text-danger">${esc(e.message)}</div>`;
			await trennen();
		}
	}

	async function trennen() {
		await S.schliessen();
	}
	S.beimVerbinden.push((info) => {
		q('verbinden', box).hidden = true;
		if (q('wlan-box', box)) q('wlan-box', box).hidden = true;
		q('trennen', box).hidden = false;
		zeigeInfo(info);
		if (adrFeld && info.ip && info.ip !== '0.0.0.0') adrFeld.value = info.ip;
		status(S.beschreibung(), true);
	});
	window.kwLeiste(q('verbinden', box).parentElement, q('trennen', box));
	S.beimTrennen.push(() => {
		status('nicht verbunden', false);
		meldung('Verbindung getrennt.');
		q('verbinden', box).hidden = false;
		if (q('wlan-box', box)) q('wlan-box', box).hidden = false;
		q('trennen', box).hidden = true;
		// zurück in den Ausgangszustand: nur der Verbinden-Bereich ist sichtbar
		q('geraet', box).hidden = true;
		q('geraet', box).innerHTML = '';
		form.hidden = true;
		form.reset();
	});
	S.log = log;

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
		tokenGesetzt = !!c.ha_token_gesetzt;
		gesetzt('mqtt_passwort', 'gespeichert – leer = unverändert', 'Passwort');
		if (form.wlan_kennwort) gesetzt('wlan_kennwort', 'Kennwort gesetzt – leer = unverändert', 'optionales WLAN-Kennwort');
		if (form.modus) form.modus.dataset.vorher = form.modus.value;
		gpioTabelle(d.gpio_pins, c.gpio);
		if (c.wlan_ssid && ![...ssidListe.options].some((o) => o.value === c.wlan_ssid))
			ssidListe.insertAdjacentHTML('afterbegin', `<option value="${esc(c.wlan_ssid)}">${esc(c.wlan_ssid)}</option>`);
		if (c.wlan_ssid) ssidListe.value = c.wlan_ssid;
		ssidAnders();
		vorbelegen();
		zeigeUpdate(d.update);
		form.hidden = false;
		sichtbar();
	}

	async function aktualisieren() {
		try { zeigeInfo(await S.senden({ cmd: 'info' }, ['info'])); } catch {}
	}

	// Leere Felder mit üblichen Standardwerten vorausfüllen (werden erst beim Speichern übernommen)
	const STANDARD = {
		ha_url: 'http://homeassistant.local:8123',
		mqtt_port: '1883',
		mqtt_benutzer: 'mqtt-panel',
		nacht_von: '22:00',
		nacht_bis: '06:30',
		zeitzone: 'CET-1CEST,M3.5.0,M10.5.0/3',
		ota_url: 'https://api.github.com/repos/Kirakodo/KiraWT32/releases/latest',
		layout_pfad: '/local/kirawt32/{panel}.json'
	};
	function vorbelegen() {
		for (const [n, v] of Object.entries(STANDARD)) {
			const f = form.elements[n];
			if (f && (!f.value.trim() || f.value === '0')) f.value = v;
		}
		if (!form.mqtt_host.value.trim()) {
			try { form.mqtt_host.value = new URL(form.ha_url.value.trim()).hostname; } catch { /* egal */ }
		}
		if (!form.panel_name.value.trim()) form.panel_name.value = 'kirawt32-panel1';
	}

	// Pflichtfelder prüfen: zum ersten fehlenden Feld springen und es blinken lassen
	let tokenGesetzt = false;
	form.addEventListener('input', (e) => e.target.classList && e.target.classList.remove('is-invalid'));
	function pruefen() {
		const fehlt = [];
		const wlan = ssidEcht && !ssidFeld.value.trim() ? (ssidListe.value === '__anders' ? ssidFeld : ssidListe) : ssidFeld;
		const ha = modus() === 'ha';
		if (ha && !ssidFeld.value.trim()) fehlt.push([wlan, 'WLAN-Netzwerk']);
		if (!ha) { /* Standard: kein Home Assistant nötig */ }
		else if (!form.ha_url.value.trim()) fehlt.push([form.ha_url, 'Home-Assistant-Adresse']);
		else if (!/^https?:\/\/[^\s/]+/.test(form.ha_url.value.trim())) fehlt.push([form.ha_url, 'Home-Assistant-Adresse (mit http:// oder https://)']);
		if (ha && !tokenGesetzt && !form.ha_token.value.trim()) fehlt.push([form.ha_token, 'Langzeit-Token']);
		const pn = form.panel_name.value.trim();
		if (!pn) fehlt.push([form.panel_name, 'Panel-Name']);
		else if (!/^[a-z0-9-]+$/.test(pn)) fehlt.push([form.panel_name, 'Panel-Name (nur a–z, 0–9 und „-“)']);
		if (form.mqtt_aktiv && form.mqtt_aktiv.checked && !form.mqtt_host.value.trim()) fehlt.push([form.mqtt_host, 'MQTT-Broker']);
		form.querySelectorAll('.is-invalid').forEach((x) => x.classList.remove('is-invalid'));
		if (!fehlt.length) return true;
		fehlt.forEach(([f]) => f.classList.add('is-invalid'));
		const [erst] = fehlt[0];
		erst.closest('details') && (erst.closest('details').open = true);
		erst.scrollIntoView({ behavior: 'smooth', block: 'center' });
		setTimeout(() => {
			erst.focus({ preventScroll: true });
			erst.classList.remove('kw-blink');
			void erst.offsetWidth;  // Animation neu starten
			erst.classList.add('kw-blink');
		}, 450);
		meldung('Bitte ausfüllen: ' + fehlt.map(([, n]) => n).join(', '), 'fehler');
		return false;
	}

	form.addEventListener('submit', async (e) => {
		e.preventDefault();
		if (!pruefen()) return;
		const cfg = {};
		for (const el of form.elements) {
			if (!el.name) continue;
			if (el.type === 'checkbox') cfg[el.name] = el.checked;
			else if (el.type === 'range' || el.type === 'number' || 'zahl' in el.dataset) cfg[el.name] = parseInt(el.value, 10) || 0;
			else cfg[el.name] = el.value.trim();
		}
		for (const f of ['wlan_passwort', 'ha_token', 'mqtt_passwort', 'wlan_kennwort']) if (!cfg[f]) delete cfg[f];
		if (form.modus && form.modus.dataset.vorher && form.modus.value !== form.modus.dataset.vorher &&
			!confirm('Betriebsart auf „' + (modus() === 'ha' ? 'Home Assistant' : 'Standard (ohne HA)') + '“ umstellen? Das Panel startet danach neu.')) return;
		cfg.gpio = gpioWerte();
		try {
			const r = await S.senden({ cmd: 'set', cfg }, ['gespeichert']);
			if (S.art === 'wlan' && cfg.wlan_kennwort) S.kennwort = cfg.wlan_kennwort;
			form.wlan_passwort.value = form.ha_token.value = form.mqtt_passwort.value = '';
			if (form.wlan_kennwort) form.wlan_kennwort.value = '';
			if (r.neustart) { meldung('Gespeichert. Das Panel startet neu und verbindet sich …', 'ok'); setTimeout(aktualisieren, 9000); }
			else { meldung('Gespeichert ✓', 'ok'); setTimeout(aktualisieren, 1500); }
		} catch (err) { meldung(err.message, 'fehler'); }
	});

	const knopf = (name, fn) => { const b = q(name, box); if (b) b.onclick = fn; };
	// WLAN: Auswahlliste aus dem Scan, „Anderes Netz“ zeigt ein Textfeld
	const ssidEcht = !!q('ssid-liste', box), ssidListe = q('ssid-liste', box) || document.createElement('select'), ssidFeld = form.wlan_ssid;
	const ssidAnders = () => { if (!ssidEcht) return; ssidFeld.hidden = ssidListe.value !== '__anders'; if (ssidListe.value !== '__anders') ssidFeld.value = ssidListe.value; };
	ssidListe.onchange = ssidAnders;
	async function wlanSuchen() {
		if (!ssidEcht) return;
		const b = q('scan', box);
		b.disabled = true;
		b.innerHTML = '<span class="spinner-border spinner-border-sm"></span>';
		const aktuell = ssidFeld.value;
		try {
			const r = await S.senden({ cmd: 'scan' }, ['scan'], 15000);
			const netze = [];
			for (const n of r.netze.sort((a, c) => c.rssi - a.rssi)) if (n.ssid && !netze.some((x) => x.ssid === n.ssid)) netze.push(n);
			const balken = (rssi) => (rssi > -55 ? '▂▄▆█' : rssi > -67 ? '▂▄▆' : rssi > -78 ? '▂▄' : '▂');
			let html = netze.map((n) => `<option value="${esc(n.ssid)}">${esc(n.ssid)}  ${balken(n.rssi)}${n.sicher ? '' : ' (offen)'}</option>`).join('');
			if (aktuell && !netze.some((n) => n.ssid === aktuell)) html = `<option value="${esc(aktuell)}">${esc(aktuell)} (gespeichert, nicht in Reichweite)</option>` + html;
			ssidListe.innerHTML = html + '<option value="__anders">Anderes Netz (versteckt) …</option>';
			ssidListe.value = aktuell || (netze[0] ? netze[0].ssid : '__anders');
			if (!ssidListe.value) ssidListe.value = '__anders';
			ssidAnders();
			if (!aktuell && ssidListe.value === '__anders') ssidFeld.value = '';
		} catch (err) { meldung(err.message, 'fehler'); }
		b.disabled = false;
		b.innerHTML = '<i class="fas fa-sync-alt"></i>';
	}
	knopf('scan', wlanSuchen);
	const befehl = (cmd, text, warte) => async () => {
		try { await S.senden({ cmd }, ['ok']); meldung(text, 'ok'); setTimeout(aktualisieren, warte); }
		catch (err) { meldung(err.message, 'fehler'); }
	};
	// Updates: klar anzeigen, was installiert ist und was es Neues gibt
	let updNeu = '';
	const dauer = (min) => (min < 60 ? 'ca. ' + Math.max(1, min) + ' Minuten' : 'ca. ' + Math.round(min / 60) + ' Stunden');
	function zeigeUpdate(u) {
		if (!u || !q('upd-text', box)) return;
		const inst = u.installiert || '–';
		updNeu = u.neueste || updNeu;
		q('upd-inst', box).textContent = inst;
		q('upd-neu', box).textContent = updNeu || 'noch nicht geprüft';
		const t = q('upd-text', box), jetzt = q('update-jetzt', box);
		let text;
		const neuer = u.verfuegbar || (updNeu && vergleich(updNeu, inst) > 0);
		if (neuer) text = `<span class="text-success fw-semibold">Version ${esc(updNeu)} ist verfügbar.</span>`;
		else if (updNeu) text = '✓ Du hast die neueste Version.';
		else text = 'Noch nicht geprüft.';
		if (u.status && /fehl|nicht erreichbar|ungültig/i.test(u.status)) text += `<br><span class="text-danger">${esc(u.status)}</span>`;
		text += '<br><span class="text-muted">' + (u.automatisch
			? (u.naechste_minuten > 0 ? 'Nächste automatische Prüfung in ' + dauer(u.naechste_minuten) + '.' : 'Automatische Prüfung läuft in Kürze.') + ' Neue Versionen werden dann ohne Nachfrage installiert.'
			: 'Automatische Updates sind aus. Updates nur mit „Jetzt updaten“.') + '</span>';
		t.innerHTML = text;
		jetzt.hidden = !neuer;
		if (neuer) jetzt.innerHTML = '<i class="fas fa-download"></i> Jetzt auf ' + esc(updNeu) + ' updaten';
	}
	function vergleich(a, b) {
		const x = String(a).split(/[.-]/).map((n) => parseInt(n, 10) || 0), y = String(b).split(/[.-]/).map((n) => parseInt(n, 10) || 0);
		for (let i = 0; i < 3; i++) if (x[i] !== y[i]) return x[i] > y[i] ? 1 : -1;
		return String(a).includes('-') === String(b).includes('-') ? 0 : String(a).includes('-') ? -1 : 1;
	}
	// neueste Version auch direkt aus dem Release-Spiegel lesen (falls das Panel noch nicht geprüft hat)
	manifest().then((m) => { if (m && m.version && !updNeu) updNeu = m.version; }).catch(() => {});
	knopf('update-pruefen', async () => {
		const b = q('update-pruefen', box);
		b.disabled = true;
		q('upd-text', box).textContent = 'Frage GitHub nach der neuesten Version …';
		try { const r = await S.senden({ cmd: 'update_pruefen' }, ['update'], 20000); zeigeUpdate(r.update); }
		catch (err) { q('upd-text', box).textContent = err.message; }
		b.disabled = false;
	});
	knopf('update-jetzt', async () => {
		try {
			await S.senden({ cmd: 'update' }, ['ok']);
			q('update-jetzt', box).hidden = true;
			q('upd-text', box).innerHTML = '<span class="fw-semibold">Update auf ' + esc(updNeu) + ' wird installiert.</span> Das Panel zeigt den Fortschritt und startet danach neu (ca. 1–2 Minuten). Bitte nicht ausstecken.';
			setTimeout(aktualisieren, 120000);
		} catch (err) { meldung(err.message, 'fehler'); }
	});
	knopf('layout', befehl('layout_neu', 'Dashboard wird neu geladen.', 3000));
	knopf('neustart', befehl('neustart', 'Panel startet neu …', 8000));
	knopf('reset', async () => {
		if (!confirm('Alle Einstellungen (WLAN, Home Assistant, Anzeige, MQTT, Anschlüsse) auf dem Panel löschen?')) return;
		await befehl('werksreset', 'Zurückgesetzt. Panel startet neu …', 8000)();
	});
	knopf('verbinden', () => verbinden(false));
	knopf('wlan-verbinden', () => verbinden(true));
	if (adrFeld) adrFeld.addEventListener('keydown', (e) => { if (e.key === 'Enter') { e.preventDefault(); verbinden(true); } });
	knopf('trennen', trennen);
	knopf('backup', () => backupSpeichern(meldung));
	const bDatei = q('backup-datei', box);
	knopf('restore', () => bDatei.click());
	if (bDatei) bDatei.onchange = async () => {
		if (bDatei.files[0]) await backupEinspielen(bDatei.files[0], meldung);
		bDatei.value = '';
		setTimeout(aktualisieren, 9000);
	};
})();
