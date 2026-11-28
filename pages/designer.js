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
		d_taste: { name: 'Taste', gruppe: 'Bedienen', icon: 'hand-pointer', b: 140, h: 80, neu: { text: 'Taste', icon: 'power', aktion: { typ: 'keine' } } },
		d_schalter: { name: 'Schalter', gruppe: 'Bedienen', icon: 'toggle-on', b: 140, h: 100, neu: { text: 'Licht', icon: 'licht', aktion: { typ: 'gpio', pin: 25 } } },
		d_regler: { name: 'Regler', gruppe: 'Bedienen', icon: 'sliders-h', b: 280, h: 70, neu: { text: 'Helligkeit', einheit: ' %', min: 0, max: 100, aktion: { typ: 'keine' } } },
		d_stepper: { name: 'Plus/Minus', gruppe: 'Bedienen', icon: 'plus-square', b: 220, h: 80, neu: { text: 'Sollwert', einheit: ' °C', min: 5, max: 30, schritt: 0.5, dezimal: 1, start: 21, aktion: { typ: 'keine' } } },
		d_seite: { name: 'Seitenwechsel', gruppe: 'Bedienen', icon: 'arrow-right', b: 140, h: 60, neu: { text: 'Weiter', icon: 'rechts', ziel: 1 } },
		d_wert: { name: 'Wert', gruppe: 'Anzeigen', icon: 'tachometer-alt', b: 140, h: 90, neu: { titel: 'Temperatur', einheit: ' °C', dezimal: 1, farbe: '#1C2029', radius: 12, quelle: { typ: 'mqtt', topic: '' } } },
		d_bogen: { name: 'Rundanzeige', gruppe: 'Anzeigen', icon: 'circle-notch', b: 140, h: 150, neu: { titel: 'Feuchte', einheit: ' %', min: 0, max: 100, dezimal: 0, quelle: { typ: 'mqtt', topic: '' } } },
		d_balken: { name: 'Balken', gruppe: 'Anzeigen', icon: 'battery-half', b: 200, h: 50, neu: { min: 0, max: 100, einheit: ' %', quelle: { typ: 'mqtt', topic: '' } } },
		d_diagramm: { name: 'Verlauf', gruppe: 'Anzeigen', icon: 'chart-line', b: 300, h: 140, neu: { titel: 'Temperatur', einheit: ' °C', dezimal: 1, punkte: 60, farbe: '#1C2029', radius: 12, quelle: { typ: 'mqtt', topic: '' } } },
		d_led: { name: 'Statuslampe', gruppe: 'Anzeigen', icon: 'circle', b: 160, h: 40, neu: { text_an: 'an', text_aus: 'aus', quelle: { typ: 'gpio', pin: 34 } } },
		d_text: { name: 'Text', gruppe: 'Anzeigen', icon: 'font', b: 200, h: 40, neu: { text: 'Text', schrift: 20 } },
		d_uhr: { name: 'Uhr', gruppe: 'Anzeigen', icon: 'clock', b: 240, h: 90, neu: { format: 'uhr', schrift: 64 } },
		d_wetter: { name: 'Wetter', gruppe: 'Anzeigen', icon: 'cloud-sun', b: 300, h: 90, neu: { ort: 'Berlin', breite: 52.52, laenge: 13.405 } },
		d_flaeche: { name: 'Fläche', gruppe: 'Gestalten', icon: 'square', b: 200, h: 100, neu: { farbe: '#1C2029', radius: 12 } },
		d_bild: { name: 'Bild', gruppe: 'Gestalten', icon: 'image', b: 160, h: 120, neu: { radius: 8 } }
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

	// ---------------- Geräte-Assistenten ----------------
	// Jedes Gerät: Felder (IP usw.) und Funktionen. Eine Funktion liefert die fertigen Element-Daten
	// (Typ, Aktion, Quelle). So muss niemand Adressen, Topics oder JSON selbst tippen.
	const enc = encodeURIComponent;
	const ipF = { k: 'ip', label: 'IP-Adresse', ph: '192.168.1.50' };
	const kanalF = (def = 0, label = 'Kanal (0 = erster)') => ({ k: 'kanal', label, typ: 'number', def });
	const GERAETE = {
		shelly1: {
			kurz: 'Shelly', name: 'Shelly (1. Generation)', info: 'Shelly 1, 1PM, 2.5, Plug S, Dimmer, RGBW – ältere Modelle ohne „Plus“/„Pro“.',
			felder: [ipF, kanalF()],
			funktionen: {
				schalter: { name: 'Ein/Aus', typ: 'd_schalter', mach: (p) => ({ icon: 'stecker', aktion: { typ: 'http', methode: 'GET', url_an: `http://${p.ip}/relay/${p.kanal}?turn=on`, url_aus: `http://${p.ip}/relay/${p.kanal}?turn=off` }, quelle: { typ: 'http', url: `http://${p.ip}/relay/${p.kanal}`, schluessel: 'ison', intervall: 5 } }) },
				leistung: { name: 'Leistung anzeigen (W)', typ: 'd_wert', mach: (p) => ({ titel: 'Leistung', einheit: ' W', dezimal: 0, quelle: { typ: 'http', url: `http://${p.ip}/meter/${p.kanal}`, schluessel: 'power', intervall: 5 } }) },
				dimmer: { name: 'Dimmer (Helligkeit)', typ: 'd_regler', mach: (p) => ({ text: 'Licht', einheit: ' %', min: 0, max: 100, aktion: { typ: 'http', methode: 'GET', url: `http://${p.ip}/light/${p.kanal}?turn=on&brightness={wert}` }, quelle: { typ: 'http', url: `http://${p.ip}/light/${p.kanal}`, schluessel: 'brightness', intervall: 10 } }) },
				rollo: { name: 'Rollladen-Position', typ: 'd_regler', mach: (p) => ({ text: 'Rollladen', einheit: ' %', min: 0, max: 100, aktion: { typ: 'http', methode: 'GET', url: `http://${p.ip}/roller/${p.kanal}?go=to_pos&roller_pos={wert}` }, quelle: { typ: 'http', url: `http://${p.ip}/roller/${p.kanal}`, schluessel: 'current_pos', intervall: 10 } }) },
				rollo_tasten: { name: 'Rollladen hoch/stopp/runter', gruppe: (p) => ['open', 'stop', 'close'].map((g, i) => ({ typ: 'd_taste', x: i * 100, b: 92, h: 70, icon: ['hoch', 'stopp', 'runter'][i], aktion: { typ: 'http', methode: 'GET', url: `http://${p.ip}/roller/${p.kanal}?go=${g}` } })) }
			}
		},
		shelly2: {
			kurz: 'Shelly', name: 'Shelly Plus / Pro / Gen3', info: 'Neuere Shelly-Geräte (Plus 1, Plus 1PM, Plus 2PM, Pro, Gen3, Plus Plug, Dimmer).',
			felder: [ipF, kanalF()],
			funktionen: {
				schalter: { name: 'Ein/Aus', typ: 'd_schalter', mach: (p) => ({ icon: 'stecker', aktion: { typ: 'http', methode: 'GET', url_an: `http://${p.ip}/rpc/Switch.Set?id=${p.kanal}&on=true`, url_aus: `http://${p.ip}/rpc/Switch.Set?id=${p.kanal}&on=false` }, quelle: { typ: 'http', url: `http://${p.ip}/rpc/Switch.GetStatus?id=${p.kanal}`, schluessel: 'output', intervall: 5 } }) },
				leistung: { name: 'Leistung anzeigen (W)', typ: 'd_wert', mach: (p) => ({ titel: 'Leistung', einheit: ' W', dezimal: 0, quelle: { typ: 'http', url: `http://${p.ip}/rpc/Switch.GetStatus?id=${p.kanal}`, schluessel: 'apower', intervall: 5 } }) },
				temperatur: { name: 'Gerätetemperatur (°C)', typ: 'd_wert', mach: (p) => ({ titel: 'Temperatur', einheit: ' °C', dezimal: 1, quelle: { typ: 'http', url: `http://${p.ip}/rpc/Switch.GetStatus?id=${p.kanal}`, schluessel: 'temperature.tC', intervall: 30 } }) },
				dimmer: { name: 'Dimmer (Helligkeit)', typ: 'd_regler', mach: (p) => ({ text: 'Licht', einheit: ' %', min: 0, max: 100, aktion: { typ: 'http', methode: 'GET', url: `http://${p.ip}/rpc/Light.Set?id=${p.kanal}&on=true&brightness={wert}` }, quelle: { typ: 'http', url: `http://${p.ip}/rpc/Light.GetStatus?id=${p.kanal}`, schluessel: 'brightness', intervall: 10 } }) },
				dimmer_schalter: { name: 'Licht Ein/Aus (Dimmer)', typ: 'd_schalter', mach: (p) => ({ icon: 'licht', aktion: { typ: 'http', methode: 'GET', url_an: `http://${p.ip}/rpc/Light.Set?id=${p.kanal}&on=true`, url_aus: `http://${p.ip}/rpc/Light.Set?id=${p.kanal}&on=false` }, quelle: { typ: 'http', url: `http://${p.ip}/rpc/Light.GetStatus?id=${p.kanal}`, schluessel: 'output', intervall: 5 } }) },
				rollo: { name: 'Rollladen-Position', typ: 'd_regler', mach: (p) => ({ text: 'Rollladen', einheit: ' %', min: 0, max: 100, aktion: { typ: 'http', methode: 'GET', url: `http://${p.ip}/rpc/Cover.GoToPosition?id=${p.kanal}&pos={wert}` }, quelle: { typ: 'http', url: `http://${p.ip}/rpc/Cover.GetStatus?id=${p.kanal}`, schluessel: 'current_pos', intervall: 10 } }) },
				rollo_tasten: { name: 'Rollladen hoch/stopp/runter', gruppe: (p) => ['Open', 'Stop', 'Close'].map((g, i) => ({ typ: 'd_taste', x: i * 100, b: 92, h: 70, icon: ['hoch', 'stopp', 'runter'][i], aktion: { typ: 'http', methode: 'GET', url: `http://${p.ip}/rpc/Cover.${g}?id=${p.kanal}` } })) }
			}
		},
		tasmota: {
			kurz: 'Tasmota', name: 'Tasmota (WLAN-Steckdose, Relais)', info: 'Geräte mit Tasmota-Firmware, Steuerung über das Heimnetz (HTTP).',
			felder: [ipF, kanalF(1, 'Relais-Nr. (1 = erstes)'), { k: 'sensor', label: 'Sensor-Name (nur für Messwerte, z. B. AM2301, DS18B20, BME280)', def: 'AM2301' }],
			funktionen: {
				schalter: { name: 'Ein/Aus', typ: 'd_schalter', mach: (p) => ({ icon: 'stecker', aktion: { typ: 'http', methode: 'GET', url_an: `http://${p.ip}/cm?cmnd=Power${p.kanal}%20On`, url_aus: `http://${p.ip}/cm?cmnd=Power${p.kanal}%20Off` }, quelle: { typ: 'http', url: `http://${p.ip}/cm?cmnd=Power${p.kanal}`, schluessel: `POWER${p.kanal}|POWER`, intervall: 5 } }) },
				dimmer: { name: 'Dimmer (Helligkeit)', typ: 'd_regler', mach: (p) => ({ text: 'Licht', einheit: ' %', min: 0, max: 100, aktion: { typ: 'http', methode: 'GET', url: `http://${p.ip}/cm?cmnd=Dimmer%20{wert}` }, quelle: { typ: 'http', url: `http://${p.ip}/cm?cmnd=Dimmer`, schluessel: 'Dimmer', intervall: 10 } }) },
				leistung: { name: 'Leistung anzeigen (W)', typ: 'd_wert', mach: (p) => ({ titel: 'Leistung', einheit: ' W', dezimal: 0, quelle: { typ: 'http', url: `http://${p.ip}/cm?cmnd=Status%2010`, schluessel: 'StatusSNS.ENERGY.Power', intervall: 10 } }) },
				energie: { name: 'Verbrauch heute (kWh)', typ: 'd_wert', mach: (p) => ({ titel: 'Heute', einheit: ' kWh', dezimal: 2, quelle: { typ: 'http', url: `http://${p.ip}/cm?cmnd=Status%2010`, schluessel: 'StatusSNS.ENERGY.Today', intervall: 60 } }) },
				temperatur: { name: 'Temperatur (Sensor)', typ: 'd_wert', mach: (p) => ({ titel: 'Temperatur', einheit: ' °C', dezimal: 1, quelle: { typ: 'http', url: `http://${p.ip}/cm?cmnd=Status%2010`, schluessel: `StatusSNS.${p.sensor}.Temperature`, intervall: 30 } }) },
				feuchte: { name: 'Luftfeuchte (Sensor)', typ: 'd_wert', mach: (p) => ({ titel: 'Feuchte', einheit: ' %', dezimal: 0, quelle: { typ: 'http', url: `http://${p.ip}/cm?cmnd=Status%2010`, schluessel: `StatusSNS.${p.sensor}.Humidity`, intervall: 30 } }) }
			}
		},
		tasmota_mqtt: {
			kurz: 'Tasmota', name: 'Tasmota über MQTT', info: 'Tasmota-Geräte am selben MQTT-Broker wie das Panel. „Topic“ steht in Tasmota unter Einstellungen → MQTT.',
			felder: [{ k: 'topic', label: 'Topic des Geräts', def: 'tasmota_1' }, { k: 'kanal', label: 'Relais-Nr. (leer bei nur einem Relais)', def: '' }, { k: 'sensor', label: 'Sensor-Name (für Messwerte)', def: 'AM2301' }],
			funktionen: {
				schalter: { name: 'Ein/Aus', typ: 'd_schalter', mach: (p) => ({ icon: 'stecker', aktion: { typ: 'mqtt', topic: `cmnd/${p.topic}/POWER${p.kanal}`, payload_an: 'ON', payload_aus: 'OFF' }, quelle: { typ: 'mqtt', topic: `stat/${p.topic}/POWER${p.kanal}` } }) },
				dimmer: { name: 'Dimmer (Helligkeit)', typ: 'd_regler', mach: (p) => ({ text: 'Licht', einheit: ' %', aktion: { typ: 'mqtt', topic: `cmnd/${p.topic}/Dimmer`, payload: '{wert}' }, quelle: { typ: 'mqtt', topic: `stat/${p.topic}/RESULT`, schluessel: 'Dimmer' } }) },
				temperatur: { name: 'Temperatur (Sensor)', typ: 'd_wert', mach: (p) => ({ titel: 'Temperatur', einheit: ' °C', dezimal: 1, quelle: { typ: 'mqtt', topic: `tele/${p.topic}/SENSOR`, schluessel: `${p.sensor}.Temperature` } }) },
				leistung: { name: 'Leistung (W)', typ: 'd_wert', mach: (p) => ({ titel: 'Leistung', einheit: ' W', dezimal: 0, quelle: { typ: 'mqtt', topic: `tele/${p.topic}/SENSOR`, schluessel: 'ENERGY.Power' } }) }
			}
		},
		wled: {
			kurz: 'LEDs', name: 'WLED (LED-Streifen)', info: 'LED-Controller mit WLED-Firmware.',
			felder: [ipF, { k: 'preset', label: 'Preset-Nr. (nur für „Preset“)', typ: 'number', def: 1 }],
			funktionen: {
				schalter: { name: 'Ein/Aus', typ: 'd_schalter', mach: (p) => ({ icon: 'licht', aktion: { typ: 'http', methode: 'POST', url: `http://${p.ip}/json/state`, body_an: '{"on":true}', body_aus: '{"on":false}' }, quelle: { typ: 'http', url: `http://${p.ip}/json/state`, schluessel: 'on', intervall: 5 } }) },
				helligkeit: { name: 'Helligkeit', typ: 'd_regler', mach: (p) => ({ text: 'LEDs', einheit: ' %', min: 0, max: 100, umrechnung: 0.3922, aktion: { typ: 'http', methode: 'POST', url: `http://${p.ip}/json/state`, body: '{"on":true,"bri":{wert255}}' }, quelle: { typ: 'http', url: `http://${p.ip}/json/state`, schluessel: 'bri', intervall: 10 } }) },
				preset: { name: 'Preset abrufen (Taste)', typ: 'd_taste', mach: (p) => ({ text: 'Preset ' + p.preset, icon: 'szene', aktion: { typ: 'http', methode: 'POST', url: `http://${p.ip}/json/state`, body: `{"ps":${p.preset}}` } }) }
			}
		},
		hue: {
			kurz: 'Hue', name: 'Philips Hue (Bridge)', info: 'Lampen und Räume über die Hue Bridge. Einmal koppeln: Knopf auf der Bridge drücken, dann „Mit Bridge koppeln“ (Panel muss verbunden sein).',
			felder: [ipF, { k: 'benutzer', label: 'Bridge-Schlüssel (entsteht beim Koppeln)', def: '' }, { k: 'licht', label: 'Lampe oder Raum', typ: 'hue', def: '' }],
			knoepfe: ['hue-koppeln', 'hue-laden'],
			funktionen: {
				schalter: { name: 'Ein/Aus', typ: 'd_schalter', mach: (p) => { const [art, id] = hueZiel(p); return { icon: 'licht', aktion: { typ: 'http', methode: 'PUT', url: `http://${p.ip}/api/${p.benutzer}/${art}/${id}/${art === 'groups' ? 'action' : 'state'}`, body_an: '{"on":true}', body_aus: '{"on":false}' }, quelle: { typ: 'http', url: `http://${p.ip}/api/${p.benutzer}/${art}/${id}`, schluessel: art === 'groups' ? 'state.any_on' : 'state.on', intervall: 5 } }; } },
				dimmer: { name: 'Helligkeit', typ: 'd_regler', mach: (p) => { const [art, id] = hueZiel(p); return { text: 'Licht', einheit: ' %', min: 0, max: 100, umrechnung: 0.3937, aktion: { typ: 'http', methode: 'PUT', url: `http://${p.ip}/api/${p.benutzer}/${art}/${id}/${art === 'groups' ? 'action' : 'state'}`, body: '{"on":true,"bri":{wert254}}' }, quelle: { typ: 'http', url: `http://${p.ip}/api/${p.benutzer}/${art}/${id}`, schluessel: art === 'groups' ? 'action.bri' : 'state.bri', intervall: 10 } }; } },
				status: { name: 'Statuslampe (an/aus)', typ: 'd_led', mach: (p) => { const [art, id] = hueZiel(p); return { quelle: { typ: 'http', url: `http://${p.ip}/api/${p.benutzer}/${art}/${id}`, schluessel: art === 'groups' ? 'state.any_on' : 'state.on', intervall: 10 } }; } }
			}
		},
		sonoff: {
			kurz: 'Sonoff', name: 'Sonoff (DIY-/LAN-Modus)', info: 'Sonoff Mini R2/R3, Basic R3 u. a. im DIY-Modus (Port 8081). Original-eWeLink-Cloud geht nicht lokal.',
			felder: [ipF],
			funktionen: {
				schalter: { name: 'Ein/Aus', typ: 'd_schalter', mach: (p) => ({ icon: 'stecker', aktion: { typ: 'http', methode: 'POST', url: `http://${p.ip}:8081/zeroconf/switch`, body_an: '{"deviceid":"","data":{"switch":"on"}}', body_aus: '{"deviceid":"","data":{"switch":"off"}}' }, quelle: { typ: 'http', methode: 'POST', url: `http://${p.ip}:8081/zeroconf/info`, body: '{"deviceid":"","data":{}}', schluessel: 'data.switch', intervall: 10 } }) }
			}
		},
		z2m: {
			kurz: 'Zigbee', name: 'Zigbee2MQTT', info: 'Zigbee-Geräte über Zigbee2MQTT am MQTT-Broker. Name = „Friendly Name“ in Zigbee2MQTT.',
			felder: [{ k: 'name', label: 'Gerätename', def: 'wohnzimmer_lampe' }, { k: 'basis', label: 'Basis-Topic', def: 'zigbee2mqtt' }],
			funktionen: {
				schalter: { name: 'Ein/Aus', typ: 'd_schalter', mach: (p) => ({ icon: 'licht', aktion: { typ: 'mqtt', topic: `${p.basis}/${p.name}/set`, payload_an: '{"state":"ON"}', payload_aus: '{"state":"OFF"}' }, quelle: { typ: 'mqtt', topic: `${p.basis}/${p.name}`, schluessel: 'state' } }) },
				dimmer: { name: 'Helligkeit', typ: 'd_regler', mach: (p) => ({ text: 'Licht', einheit: ' %', umrechnung: 0.3922, aktion: { typ: 'mqtt', topic: `${p.basis}/${p.name}/set`, payload: '{"state":"ON","brightness":{wert255}}' }, quelle: { typ: 'mqtt', topic: `${p.basis}/${p.name}`, schluessel: 'brightness' } }) },
				temperatur: { name: 'Temperatur', typ: 'd_wert', mach: (p) => ({ titel: 'Temperatur', einheit: ' °C', dezimal: 1, quelle: { typ: 'mqtt', topic: `${p.basis}/${p.name}`, schluessel: 'temperature' } }) },
				feuchte: { name: 'Luftfeuchte', typ: 'd_wert', mach: (p) => ({ titel: 'Feuchte', einheit: ' %', dezimal: 0, quelle: { typ: 'mqtt', topic: `${p.basis}/${p.name}`, schluessel: 'humidity' } }) },
				kontakt: { name: 'Fenster/Tür (Statuslampe)', typ: 'd_led', mach: (p) => ({ text_an: 'zu', text_aus: 'offen', farbe_an: '#30A46C', farbe_aus: '#E5484D', quelle: { typ: 'mqtt', topic: `${p.basis}/${p.name}`, schluessel: 'contact' } }) },
				bewegung: { name: 'Bewegung (Statuslampe)', typ: 'd_led', mach: (p) => ({ text_an: 'Bewegung', text_aus: 'ruhig', farbe_an: '#F5A623', quelle: { typ: 'mqtt', topic: `${p.basis}/${p.name}`, schluessel: 'occupancy' } }) },
				batterie: { name: 'Batterie (Balken)', typ: 'd_balken', mach: (p) => ({ einheit: ' %', min: 0, max: 100, quelle: { typ: 'mqtt', topic: `${p.basis}/${p.name}`, schluessel: 'battery' } }) }
			}
		},
		iobroker: {
			kurz: 'ioBroker', name: 'ioBroker (simple-api)', info: 'Datenpunkte in ioBroker über den Adapter „simple-api“ (Port 8087).',
			felder: [ipF, { k: 'port', label: 'Port', typ: 'number', def: 8087 }, { k: 'id', label: 'Datenpunkt-ID', def: 'hm-rpc.0.ABC123.1.STATE' }],
			funktionen: {
				schalter: { name: 'Ein/Aus', typ: 'd_schalter', mach: (p) => ({ icon: 'power', aktion: { typ: 'http', methode: 'GET', url_an: `http://${p.ip}:${p.port}/set/${enc(p.id)}?value=true`, url_aus: `http://${p.ip}:${p.port}/set/${enc(p.id)}?value=false` }, quelle: { typ: 'http', url: `http://${p.ip}:${p.port}/getPlainValue/${enc(p.id)}`, intervall: 5 } }) },
				wert: { name: 'Wert anzeigen', typ: 'd_wert', mach: (p) => ({ titel: 'Wert', quelle: { typ: 'http', url: `http://${p.ip}:${p.port}/getPlainValue/${enc(p.id)}`, intervall: 10 } }) },
				regler: { name: 'Wert setzen (Regler)', typ: 'd_regler', mach: (p) => ({ text: 'Wert', aktion: { typ: 'http', methode: 'GET', url: `http://${p.ip}:${p.port}/set/${enc(p.id)}?value={wert}` }, quelle: { typ: 'http', url: `http://${p.ip}:${p.port}/getPlainValue/${enc(p.id)}`, intervall: 10 } }) },
				sollwert: { name: 'Sollwert (Plus/Minus)', typ: 'd_stepper', mach: (p) => ({ text: 'Soll', einheit: ' °C', min: 5, max: 30, schritt: 0.5, dezimal: 1, aktion: { typ: 'http', methode: 'GET', url: `http://${p.ip}:${p.port}/set/${enc(p.id)}?value={wert}` }, quelle: { typ: 'http', url: `http://${p.ip}:${p.port}/getPlainValue/${enc(p.id)}`, intervall: 15 } }) }
			}
		},
		gpio: {
			kurz: 'Relais', name: 'Relais / Eingang am Panel', info: 'Anschlüsse des Panels. Pins vorher im Konfigurator unter „Anschlüsse (GPIO)“ einrichten.',
			felder: [{ k: 'pin', label: 'Pin', typ: 'pin', def: 25 }],
			funktionen: {
				schalter: { name: 'Relais Ein/Aus', typ: 'd_schalter', mach: (p) => ({ icon: 'stecker', aktion: { typ: 'gpio', pin: +p.pin } }) },
				taster: { name: 'Relais umschalten (Taste)', typ: 'd_taste', mach: (p) => ({ icon: 'power', aktion: { typ: 'gpio', pin: +p.pin, wert: 'umschalten' } }) },
				pwm: { name: 'Dimmen (PWM)', typ: 'd_regler', mach: (p) => ({ text: 'Licht', einheit: ' %', aktion: { typ: 'gpio', pin: +p.pin } }) },
				eingang: { name: 'Eingang (Statuslampe)', typ: 'd_led', mach: (p) => ({ text_an: 'geschlossen', text_aus: 'offen', quelle: { typ: 'gpio', pin: +p.pin } }) },
				analog: { name: 'Analogwert (mV)', typ: 'd_wert', mach: (p) => ({ titel: 'Spannung', einheit: ' mV', quelle: { typ: 'gpio', pin: +p.pin } }) }
			}
		},
		webhook: {
			kurz: 'Webhook', name: 'Webhook / Node-RED / eigene Adresse', info: 'Ruft eine beliebige Adresse auf, z. B. einen Node-RED- oder Home-Assistant-Webhook.',
			felder: [{ k: 'url', label: 'Adresse', def: 'http://192.168.1.10:1880/panel' }, { k: 'methode', label: 'Methode', typ: 'wahl', wahl: ['GET', 'POST', 'PUT'], def: 'POST' }],
			funktionen: {
				taste: { name: 'Taste', typ: 'd_taste', mach: (p) => ({ icon: 'power', aktion: { typ: 'http', methode: p.methode, url: p.url, body: p.methode === 'GET' ? '' : '{"panel":"{panel}"}' } }) },
				schalter: { name: 'Schalter (sendet an/aus)', typ: 'd_schalter', mach: (p) => ({ icon: 'power', aktion: { typ: 'http', methode: p.methode, url: p.url, body_an: '{"an":true}', body_aus: '{"an":false}' } }) },
				regler: { name: 'Regler (sendet Wert)', typ: 'd_regler', mach: (p) => ({ text: 'Wert', aktion: { typ: 'http', methode: p.methode, url: p.url, body: '{"wert":{wert}}' } }) }
			}
		},
		bosch: {
			kurz: 'Bosch', name: 'Bosch Smart Home / Alarm', nichtDirekt: true,
			info: 'Geht nicht direkt vom Panel: Bosch Smart Home verlangt ein Client-Zertifikat und eine Kopplung am Controller (mit Systempasswort), die Bosch-Alarmzentralen ein eigenes Protokoll. ' +
				'So geht es trotzdem: Bosch in ioBroker (Adapter „bosch-shc“) oder Home Assistant („Bosch SHC“ bzw. „Bosch Alarm“) einbinden und von dort per MQTT oder ioBroker simple-api ans Panel geben – dann hier „ioBroker“ oder MQTT wählen.',
			felder: [], funktionen: {}
		}
	};
	const hueZiel = (p) => (String(p.licht).startsWith('g') ? ['groups', String(p.licht).slice(1)] : ['lights', String(p.licht || '1')]);

	// ---------------- Zustand ----------------
	const leer = () => ({ format: 1, frei: true, kopfzeile: true, navigation: 'tabs', ausrichtung: 'hoch', seiten: [{ titel: 'Start', hintergrund: '', elemente: [] }], bilder: {} });
	let D = leer(), seite = 0, auswahl = null, zoom = 1;
	try { const g = JSON.parse(localStorage.getItem(SPEICHER)); if (g && g.seiten) D = Object.assign(leer(), g); } catch {}
	let speicherUhr = 0;
	// Rückgängig/Wiederholen: Schnappschüsse ohne Bilder (die bleiben erhalten)
	const schnapp = () => JSON.stringify({ ...D, bilder: undefined });
	let zurueckListe = [], vorListe = [], letzter = schnapp(), letzteZeit = 0;
	const merken = () => {
		const j = schnapp();
		if (j !== letzter) {
			if (Date.now() - letzteZeit > 700) { zurueckListe.push(letzter); if (zurueckListe.length > 80) zurueckListe.shift(); }
			vorListe = [];
			letzter = j;
			letzteZeit = Date.now();
		}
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
	const knopf = (d, icon, text, art = 'outline-secondary', titel = '') => `<button type="button" class="btn btn-${art} btn-sm" data-d="${d}" title="${esc(titel || text)}"><i class="fas fa-${icon}"></i>${text ? ' ' + text : ''}</button>`;
	box.innerHTML = `
	<h2><i class="fas fa-pencil-ruler"></i> Designer <small class="text-muted fs-6">für die Standard-Firmware (ohne HA)</small></h2>
	<div class="d-flex flex-wrap gap-2 align-items-center mb-2" data-d="leiste">
		<button type="button" class="btn btn-primary btn-sm" data-d="usb"><i class="fab fa-usb"></i> Per USB verbinden</button>
		<div class="input-group input-group-sm w-auto" data-d="wlan-box">
			<input class="form-control" data-d="adresse" placeholder="IP oder Panelname.local" style="max-width:13rem">
			<button type="button" class="btn btn-outline-primary" data-d="wlan"><i class="fas fa-wifi"></i> Per WLAN</button>
		</div>
		<button type="button" class="btn btn-outline-secondary btn-sm" data-d="trennen" hidden>Trennen</button>
		<span class="badge text-bg-secondary" data-d="status">nicht verbunden</span>
		<span class="ms-auto"></span>
		${knopf('senden', 'upload', 'Aufs Panel übertragen', 'success')}
		${knopf('laden', 'download', 'Vom Panel laden')}
	</div>
	<div class="d-flex flex-wrap gap-1 align-items-center mb-3 small border rounded p-1">
		${knopf('rueck', 'undo', '', 'outline-secondary', 'Rückgängig (Strg+Z)')}${knopf('vor', 'redo', '', 'outline-secondary', 'Wiederholen (Strg+Y)')}
		<span class="vr mx-1"></span>
		<select class="form-select form-select-sm w-auto" data-d="ausrichtung" title="Ausrichtung des Panels"><option value="hoch">Hochformat 320×480</option><option value="quer">Querformat 480×320</option></select>
		<div class="form-check form-switch m-0 mx-1"><input class="form-check-input" type="checkbox" data-d="kopfzeile" id="kwd-kopf"><label class="form-check-label" for="kwd-kopf">Kopfzeile</label></div>
		<select class="form-select form-select-sm w-auto" data-d="navigation" title="Seitenwechsel"><option value="tabs">Reiter unten</option><option value="wischen">Nur wischen</option></select>
		<span class="vr mx-1"></span>
		${knopf('export', 'file-export', 'Exportieren')}${knopf('import', 'file-import', 'Importieren')}
		<input type="file" accept=".json,application/json" data-d="import-datei" hidden>
		${knopf('neu', 'trash-alt', 'Alles neu', 'outline-danger')}
	</div>
	<div class="row g-3">
		<div class="col-xl-3 col-lg-4">
			<ul class="nav nav-tabs nav-fill small" data-d="reiter">
				<li class="nav-item"><a href="#" class="nav-link active" data-reiter="elemente">Elemente</a></li>
				<li class="nav-item"><a href="#" class="nav-link" data-reiter="geraete">Geräte</a></li>
				<li class="nav-item"><a href="#" class="nav-link" data-reiter="vorlagen">Vorlagen</a></li>
				<li class="nav-item"><a href="#" class="nav-link" data-reiter="ebenen">Ebenen</a></li>
			</ul>
			<div class="border border-top-0 rounded-bottom p-2 mb-2" style="max-height:640px;overflow:auto">
				<div data-tab="elemente"></div>
				<div data-tab="geraete" hidden></div>
				<div data-tab="vorlagen" hidden></div>
				<div data-tab="ebenen" hidden></div>
			</div>
			<input type="file" accept="image/*" data-d="bild-datei" hidden>
		</div>
		<div class="col-xl-5 col-lg-8">
			<div class="d-flex flex-wrap gap-1 mb-2 align-items-center" data-d="seiten"></div>
			<div class="d-flex flex-wrap gap-2 align-items-center mb-2 small">
				<label>Seiten-Hintergrund <input type="color" data-d="hintergrund" class="form-control form-control-color form-control-sm d-inline-block align-middle" style="width:2.2rem"></label>
				<button type="button" class="btn btn-link btn-sm p-0" data-d="hintergrund-weg">Standard</button>
				<span class="ms-auto text-muted" data-d="pos"></span>
			</div>
			<div data-d="buehne" style="overflow:auto;max-width:100%"><div data-d="geraet" style="position:relative;border:10px solid #222;border-radius:14px;box-sizing:content-box;background:${FARBEN.bg};font-family:system-ui,sans-serif;user-select:none;touch-action:none;margin:0 auto"></div></div>
			<p class="small text-muted mt-2 mb-0">Ziehen = verschieben · Ecke unten rechts = Größe · Pfeiltasten = fein verschieben · <kbd>Entf</kbd> löschen · <kbd>Strg</kbd>+<kbd>D</kbd> verdoppeln · <kbd>Strg</kbd>+<kbd>Z</kbd> rückgängig</p>
		</div>
		<div class="col-xl-4">
			<div data-d="eigenschaften"></div>
		</div>
	</div>
	<p class="mt-2 mb-0 fw-semibold" data-d="meldung" role="status"></p>`;
	const $ = (n) => box.querySelector(`[data-d="${n}"]`);
	const tab = (n) => box.querySelector(`[data-tab="${n}"]`);
	const geraet = $('geraet');
	const meld = (t, art = '') => { const m = $('meldung'); m.textContent = t; m.className = 'mt-2 mb-0 fw-semibold' + (art === 'ok' ? ' text-success' : art === 'fehler' ? ' text-danger' : ''); };

	// Reiter links
	$('reiter').addEventListener('click', (ev) => {
		const a = ev.target.closest('[data-reiter]');
		if (!a) return;
		ev.preventDefault();
		box.querySelectorAll('[data-reiter]').forEach((x) => x.classList.toggle('active', x === a));
		box.querySelectorAll('[data-tab]').forEach((x) => (x.hidden = x.dataset.tab !== a.dataset.reiter));
		if (a.dataset.reiter === 'ebenen') ebenen();
	});
	// Elemente nach Gruppen
	tab('elemente').innerHTML = ['Bedienen', 'Anzeigen', 'Gestalten'].map((g) => `<div class="small fw-semibold text-muted mt-1 mb-1">${g}</div>
		<div class="d-grid gap-1 mb-2" style="grid-template-columns:1fr 1fr">${Object.entries(TYPEN).filter(([, d]) => d.gruppe === g).map(([t, d]) => `<button type="button" class="btn btn-outline-secondary btn-sm text-start text-truncate" data-typ="${t}"><i class="fas fa-${d.icon} fa-fw"></i> ${d.name}</button>`).join('')}</div>`).join('') +
		'<div class="form-text">Anklicken fügt das Element an einer freien Stelle ein.</div>';
	// Vorlagen
	tab('vorlagen').innerHTML = '<div class="small fw-semibold text-muted mb-1">Bausteine</div><div class="list-group list-group-flush small mb-2">' +
		VORLAGEN.map((v, i) => `<button type="button" class="list-group-item list-group-item-action py-1" data-vorlage="${i}"><i class="fas fa-plus-circle text-success"></i> ${esc(v.name)}</button>`).join('') +
		'</div><div class="small fw-semibold text-muted mb-1">Ganze Seiten</div><div class="list-group list-group-flush small">' +
		SEITEN_VORLAGEN.map((v, i) => `<button type="button" class="list-group-item list-group-item-action py-1" data-seitenvorlage="${i}"><i class="fas fa-file-alt text-primary"></i> ${esc(v.name)}</button>`).join('') + '</div>';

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
				const vert = e.h > e.b, ak = farbe(e.farbe_an, FARBEN.accent);
				return `<div style="position:relative;height:100%;color:${tf};font-size:14px"><div style="position:absolute;${vert ? 'bottom:2px' : 'top:2px'};left:0;right:0;text-align:center">60${esc(e.einheit || '')}</div>
					<div style="position:absolute;left:4px;right:4px;${vert ? 'top:4px;bottom:22px' : 'bottom:4px;top:22px'};background:#3a3f4b;border-radius:6px;overflow:hidden"><div style="position:absolute;left:0;bottom:0;${vert ? 'right:0;height:60%' : 'top:0;width:60%'};background:${ak}"></div></div></div>`;
			}
			case 'd_uhr': return mitte(e.format === 'datum' ? 'Samstag, 28.11.2026' : e.format === 'sekunden' ? '12:34:56' : e.format === 'beides' ? '12:34<br><span style="font-size:14px">Samstag, 28.11.</span>' : '12:34', sch);
			case 'd_bogen': {
				const d = Math.min(e.b, e.h - (e.titel ? 18 : 0)) - 6, ak = farbe(e.farbe_an, FARBEN.accent), r = d / 2, sw = Math.max(6, d / 9);
				const bogen = (von, bis) => { const p = (a) => [r + (r - sw / 2) * Math.cos(a * Math.PI / 180), r + (r - sw / 2) * Math.sin(a * Math.PI / 180)]; const [x1, y1] = p(von), [x2, y2] = p(bis); return `M${x1},${y1} A${r - sw / 2},${r - sw / 2} 0 ${(bis - von + 360) % 360 > 180 ? 1 : 0} 1 ${x2},${y2}`; };
				return `<div style="position:relative;height:100%;color:${tf}"><svg width="${d}" height="${d}" style="position:absolute;left:${(e.b - d) / 2}px;top:2px"><path d="${bogen(135, 405)}" stroke="#3a3f4b" stroke-width="${sw}" fill="none" stroke-linecap="round"/><path d="${bogen(135, 270)}" stroke="${ak}" stroke-width="${sw}" fill="none" stroke-linecap="round"/></svg>
					<div style="position:absolute;left:0;right:0;top:${2 + d / 2 - 14}px;text-align:center;font-size:${d > 120 ? 28 : 20}px">${esc((e.format || '{wert}' + (e.einheit || '')).replace('{wert}', '55'))}</div>${e.titel ? `<div style="position:absolute;bottom:2px;left:0;right:0;text-align:center;font-size:14px;color:${farbe(e.titelfarbe, FARBEN.dim)}">${esc(e.titel)}</div>` : ''}</div>`;
			}
			case 'd_led': {
				const d = Math.max(8, Math.min(64, e.h - 8)), txt = e.text_an || e.text || '';
				return `<div style="display:flex;align-items:center;gap:8px;height:100%;padding-left:4px;color:${tf};font-size:${e.schrift || 20}px;${txt ? '' : 'justify-content:center'}"><span style="flex:none;width:${d}px;height:${d}px;border-radius:50%;background:${farbe(e.farbe_an, '#30A46C')};box-shadow:0 0 10px ${farbe(e.farbe_an, '#30A46C')}"></span>${esc(txt)}</div>`;
			}
			case 'd_diagramm': {
				const ak = farbe(e.farbe_an, FARBEN.accent), w = e.b - 12, h = Math.max(20, e.h - 34);
				const pts = Array.from({ length: 24 }, (_, i) => `${(i / 23) * w},${h / 2 - Math.sin(i / 3.5) * h / 3 - i * h / 80}`).join(' ');
				return `<div style="position:relative;height:100%;color:${tf}">${e.titel ? `<div style="position:absolute;left:6px;top:6px;font-size:14px;color:${farbe(e.titelfarbe, FARBEN.dim)}">${esc(e.titel)}</div>` : ''}<div style="position:absolute;right:6px;top:2px;font-size:20px">21.5${esc(e.einheit || '')}</div>
					<svg width="${w}" height="${h}" style="position:absolute;left:6px;bottom:4px"><polyline points="${pts}" fill="none" stroke="${ak}" stroke-width="2"/></svg></div>`;
			}
			case 'd_stepper': {
				const ak = farbe(e.farbe_an, FARBEN.accent), bw = Math.min(e.h - 8, e.b / 4);
				const k = (ic, seite) => `<div style="position:absolute;${seite}:4px;top:4px;bottom:4px;width:${bw}px;background:${ak};border-radius:10px;display:flex;align-items:center;justify-content:center;color:#fff;font-size:24px"><i class="fas fa-${ic}"></i></div>`;
				return `<div style="position:relative;height:100%;color:${tf}">${k('minus', 'left')}${k('plus', 'right')}${e.text && e.h >= 60 ? `<div style="position:absolute;top:4px;left:0;right:0;text-align:center;font-size:14px;color:${farbe(e.titelfarbe, FARBEN.dim)}">${esc(e.text)}</div>` : ''}
					<div style="position:absolute;left:0;right:0;top:50%;transform:translateY(-40%);text-align:center;font-size:${e.schrift || (e.h >= 80 ? 28 : 20)}px">${esc(String(e.start ?? e.min ?? 0) + (e.einheit || ''))}</div></div>`;
			}
			case 'd_wetter': {
				const gross = e.h >= 110;
				return `<div style="position:relative;height:100%;color:${tf};display:flex;align-items:center;gap:12px;padding:0 8px"><i class="fas fa-cloud-sun" style="color:${FARBEN.accent};font-size:${gross ? 56 : 28}px"></i><span style="font-size:${gross ? 56 : 28}px">7°</span>${e.b >= 200 || gross ? `<span style="margin-left:auto;font-size:13px;color:${FARBEN.dim};text-align:right">Teils bewölkt<br>9° / 3° · 80 %</span>` : ''}</div>`;
			}
			case 'd_bild': return e.datei && D.bilder[e.datei] ? `<img src="${D.bilder[e.datei]}" style="width:100%;height:100%;object-fit:contain;pointer-events:none">` : mitte('<i class="fas fa-image"></i> kein Bild', 14);
			default: return '';
		}
	}
	function stil(e) {
		const knopf = ['d_taste', 'd_seite', 'd_schalter', 'd_stepper', 'd_wetter'].includes(e.typ);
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
		$('rueck').disabled = !zurueckListe.length;
		$('vor').disabled = !vorListe.length;
		if (!tab('ebenen').hidden) ebenen();
	}
	// Ebenen: alle Elemente der Seite, oben = vorne
	const kurzname = (e) => (TYPEN[e.typ] ? TYPEN[e.typ].name : e.typ) + (e.text || e.titel || e.text_an ? ': ' + (e.text || e.titel || e.text_an) : '') + (e.geraet && GERAETE[e.geraet.id] && e.text !== GERAETE[e.geraet.id].kurz ? ' · ' + GERAETE[e.geraet.id].kurz : '');
	function ebenen() {
		const L = P().elemente;
		tab('ebenen').innerHTML = L.length ? '<div class="list-group list-group-flush small">' + L.map((e, i) => i).reverse().map((i) =>
			`<button type="button" class="list-group-item list-group-item-action py-1 d-flex align-items-center gap-2${auswahl === i ? ' active' : ''}" data-ebene="${i}"><i class="fas fa-${(TYPEN[L[i].typ] || {}).icon || 'square'} fa-fw"></i><span class="text-truncate">${esc(kurzname(L[i]))}</span></button>`).join('') + '</div><div class="form-text">Oben = im Vordergrund. Reihenfolge im Bereich „Eigenschaften“ ändern.</div>'
			: '<p class="small text-muted mb-0">Diese Seite ist noch leer.</p>';
	}
	tab('ebenen').addEventListener('click', (ev) => {
		const b = ev.target.closest('[data-ebene]');
		if (!b) return;
		auswahl = +b.dataset.ebene;
		zeichnen(); eigenschaften();
	});

	// ---------------- Eigenschaften ----------------
	const feld = (label, html, breit = 12) => `<div class="col-${breit}"><label class="form-label small mb-0">${label}</label>${html}</div>`;
	const inp = (k, v, typ = 'text', extra = '') => `<input class="form-control form-control-sm" data-k="${k}" type="${typ}" value="${esc(v ?? '')}" ${extra}>`;
	const sel = (k, v, opts) => `<select class="form-select form-select-sm" data-k="${k}">${opts.map(([w, t]) => `<option value="${esc(w)}"${String(v ?? '') === String(w) ? ' selected' : ''}>${esc(t)}</option>`).join('')}</select>`;
	const farbFeld = (k, v, leerText = 'Standard') => `<div class="input-group input-group-sm"><input type="color" class="form-control form-control-color" data-k="${k}" value="${farbe(v, '#000000')}" ${v ? '' : 'data-leer="1"'}><button type="button" class="btn btn-outline-secondary" data-weg="${k}">${v ? 'zurück' : leerText}</button></div>`;
	const ICON_OPT = [['', '– kein Icon –'], ...Object.keys(ICONS).map((k) => [k, k])];
	const PIN_OPT = PINS.map((p) => [p, 'GPIO ' + p]);
	const SCHRIFT = [[14, 'klein (14)'], [20, 'normal (20)'], [28, 'groß (28)'], [64, 'riesig (64)']];

	// --- Geräte-Formular (links im Reiter „Geräte“ und rechts bei der Aktion) ---
	const hueListen = {};  // ip -> [[id, name]]
	function geraetFelder(g, st, prefix) {
		const G = GERAETE[g];
		return G.felder.map((f) => {
			const v = st.p[f.k] ?? f.def ?? '';
			const at = `data-${prefix}-feld="${f.k}"`;
			let html;
			if (f.typ === 'pin') html = `<select class="form-select form-select-sm" ${at}>${PINS.map((n) => `<option value="${n}"${+v === n ? ' selected' : ''}>GPIO ${n}</option>`).join('')}</select>`;
			else if (f.typ === 'wahl') html = `<select class="form-select form-select-sm" ${at}>${f.wahl.map((w) => `<option${w === v ? ' selected' : ''}>${w}</option>`).join('')}</select>`;
			else if (f.typ === 'hue' && hueListen[st.p.ip]) html = `<select class="form-select form-select-sm" ${at}>${hueListen[st.p.ip].map(([id, n]) => `<option value="${esc(id)}"${String(v) === id ? ' selected' : ''}>${esc(n)}</option>`).join('')}</select>`;
			else html = `<input class="form-control form-control-sm" ${at} type="${f.typ === 'number' ? 'number' : 'text'}" value="${esc(v)}" placeholder="${esc(f.ph || '')}">`;
			return `<div class="col-12"><label class="form-label small mb-0">${esc(f.label)}</label>${html}</div>`;
		}).join('') + (G.knoepfe || []).map((k) => k === 'hue-koppeln'
			? `<div class="col-6"><button type="button" class="btn btn-sm btn-outline-primary w-100" data-${prefix}-knopf="hue-koppeln"><i class="fas fa-link"></i> Mit Bridge koppeln</button></div>`
			: `<div class="col-6"><button type="button" class="btn btn-sm btn-outline-secondary w-100" data-${prefix}-knopf="hue-laden"><i class="fas fa-list"></i> Lampen laden</button></div>`).join('');
	}
	function geraetFunktionen(g, nurTyp) {
		return Object.entries(GERAETE[g].funktionen).filter(([, f]) => !nurTyp || f.typ === nurTyp || !f.typ);
	}
	async function hueKnopf(art, st) {
		const s = S();
		if (!s || !s.offen()) throw new Error('Erst mit dem Panel verbinden (oben), das Panel spricht mit der Bridge.');
		if (!st.p.ip) throw new Error('Bitte die IP-Adresse der Bridge eintragen (steht in der Hue-App unter Einstellungen → Bridges).');
		const http = async (methode, url, body = '') => {
			const r = await s.senden({ cmd: 'http', methode, url, body }, ['http'], 12000).catch((e) => { throw /Unbekannter Befehl/.test(e.message) ? new Error('Dafür braucht das Panel Firmware 0.8.0 oder neuer (Konfigurator → Jetzt updaten).') : e; });
			if (r.status <= 0) throw new Error('Bridge unter ' + st.p.ip + ' nicht erreichbar.');
			return JSON.parse(r.body || 'null');
		};
		if (art === 'hue-koppeln') {
			const a = await http('POST', `http://${st.p.ip}/api`, '{"devicetype":"kirawt32#panel"}');
			const x = Array.isArray(a) ? a[0] : null;
			if (x && x.success && x.success.username) { st.p.benutzer = x.success.username; return 'Gekoppelt ✓ Jetzt „Lampen laden“.'; }
			if (x && x.error && x.error.type === 101) throw new Error('Bitte zuerst den runden Knopf auf der Bridge drücken und innerhalb von 30 Sekunden nochmal „Mit Bridge koppeln“ klicken.');
			throw new Error('Kopplung fehlgeschlagen: ' + JSON.stringify(a).slice(0, 120));
		}
		if (!st.p.benutzer) throw new Error('Erst „Mit Bridge koppeln“.');
		const lampen = await http('GET', `http://${st.p.ip}/api/${st.p.benutzer}/lights`);
		const raeume = await http('GET', `http://${st.p.ip}/api/${st.p.benutzer}/groups`).catch(() => ({}));
		if (Array.isArray(lampen)) throw new Error('Bridge lehnt den Schlüssel ab – bitte neu koppeln.');
		hueListen[st.p.ip] = [...Object.entries(lampen || {}).map(([id, l]) => [id, 'Lampe: ' + l.name]), ...Object.entries(raeume || {}).map(([id, g]) => ['g' + id, (g.type === 'Room' ? 'Raum: ' : 'Gruppe: ') + g.name])];
		if (!st.p.licht && hueListen[st.p.ip][0]) st.p.licht = hueListen[st.p.ip][0][0];
		return hueListen[st.p.ip].length + ' Lampen/Räume gefunden ✓';
	}
	// Funktion anwenden: Element-Daten aus dem Gerät erzeugen
	function geraetDaten(st) {
		const G = GERAETE[st.id], F = G.funktionen[st.f];
		const p = {};
		G.felder.forEach((f) => (p[f.k] = String(st.p[f.k] ?? f.def ?? '').trim()));
		if (G.felder.some((f) => f.k === 'ip') && !p.ip) throw new Error('Bitte die IP-Adresse des Geräts eintragen.');
		return { F, p, daten: F.gruppe ? F.gruppe(p) : { typ: F.typ, ...F.mach(p) } };
	}
	let tabGeraet = { id: 'shelly2', p: {}, f: '' };
	function geraeteTab() {
		const st = tabGeraet, G = GERAETE[st.id];
		const fn = geraetFunktionen(st.id);
		if (!fn.some(([k]) => k === st.f)) st.f = fn[0] ? fn[0][0] : '';
		tab('geraete').innerHTML = `<label class="form-label small mb-0">Gerät</label>
			<select class="form-select form-select-sm mb-1" data-tg="id">${Object.entries(GERAETE).map(([k, g]) => `<option value="${k}"${k === st.id ? ' selected' : ''}>${esc(g.name)}</option>`).join('')}</select>
			<div class="form-text mt-0 mb-2">${esc(G.info || '')}</div>
			${G.nichtDirekt ? '' : `<div class="row g-1 mb-2">${geraetFelder(st.id, st, 'tg')}</div>
			<label class="form-label small mb-0">Was soll aufs Display?</label>
			<select class="form-select form-select-sm mb-2" data-tg="f">${fn.map(([k, f]) => `<option value="${k}"${k === st.f ? ' selected' : ''}>${esc(f.name)}</option>`).join('')}</select>
			<button type="button" class="btn btn-success btn-sm w-100" data-tg-einfuegen><i class="fas fa-plus"></i> Aufs Display einfügen</button>`}
			<p class="small mt-2 mb-0" data-tg-meld></p>`;
	}
	tab('geraete').addEventListener('input', (ev) => {
		const f = ev.target;
		if (f.dataset.tg === 'id') { tabGeraet = { id: f.value, p: {}, f: '' }; geraeteTab(); }
		else if (f.dataset.tg === 'f') tabGeraet.f = f.value;
		else if (f.dataset.tgFeld) tabGeraet.p[f.dataset.tgFeld] = f.value;
	});
	tab('geraete').addEventListener('click', async (ev) => {
		const m = tab('geraete').querySelector('[data-tg-meld]');
		const kn = ev.target.closest('[data-tg-knopf]');
		if (kn) {
			try { const t = await hueKnopf(kn.dataset.tgKnopf, tabGeraet); geraeteTab(); tab('geraete').querySelector('[data-tg-meld]').innerHTML = '<span class="text-success">' + esc(t) + '</span>'; }
			catch (e) { m.innerHTML = '<span class="text-danger">' + esc(e.message) + '</span>'; }
			return;
		}
		if (!ev.target.closest('[data-tg-einfuegen]')) return;
		try {
			const { F, p, daten } = geraetDaten(tabGeraet);
			const name = GERAETE[tabGeraet.id].kurz;
			if (F.gruppe) {
				const hoehe = Math.max(...daten.map((e) => (e.y || 0) + e.h)), breite = Math.max(...daten.map((e) => (e.x || 0) + e.b));
				const pos = freiePos(Math.min(breite, W()), Math.min(hoehe, nutzH()));
				const start = P().elemente.length;
				daten.forEach((e) => einfuegen({ ...e, x: pos.x + (e.x || 0), y: pos.y + (e.y || 0) }));
				auswahl = start;
			} else {
				const T = TYPEN[daten.typ];
				const e = { b: T.b, h: T.h, ...JSON.parse(JSON.stringify(T.neu)), aktion: undefined, quelle: undefined, ...daten, geraet: { id: tabGeraet.id, p, f: tabGeraet.f } };
				if (!e.aktion) delete e.aktion;
				if (!e.quelle) delete e.quelle;
				if (['d_schalter', 'd_taste'].includes(e.typ) && !daten.text) e.text = name;
				einfuegen(e);
			}
			merken(); zeichnen(); eigenschaften();
			m.innerHTML = '<span class="text-success">Eingefügt ✓ Rechts kannst du Text und Aussehen anpassen.</span>';
		} catch (e) { m.innerHTML = '<span class="text-danger">' + esc(e.message) + '</span>'; }
	});

	const abschnitt = (id, titel, inhalt, offen = true) => `<details class="border rounded mb-2" data-abschnitt="${id}"${(abschnittOffen[id] ?? offen) ? ' open' : ''}><summary class="px-2 py-1 small fw-semibold bg-body-tertiary rounded">${titel}</summary><div class="p-2">${inhalt}</div></details>`;
	const abschnittOffen = {};
	function eigenschaften() {
		const ziel = $('eigenschaften');
		const e = P().elemente[auswahl];
		if (!e) { ziel.innerHTML = '<div class="border rounded p-3 small text-muted"><i class="fas fa-mouse-pointer"></i> Element auf dem Display anklicken, um es zu bearbeiten.<br><br>Neu hier? Links unter <strong>Geräte</strong> ein Gerät wählen (z. B. Shelly), IP eintragen, „Aufs Display einfügen“ – fertig.</div>'; return; }
		const t = e.typ, T = TYPEN[t] || { name: t, icon: 'square' };
		const a = e.aktion || { typ: 'keine' }, q = e.quelle || { typ: '' };
		let h = `<div class="d-flex align-items-center mb-2"><strong><i class="fas fa-${T.icon}"></i> ${esc(T.name)}</strong>
			<div class="ms-auto btn-group btn-group-sm">
				<button type="button" class="btn btn-outline-secondary" data-tu="vor" title="nach vorne"><i class="fas fa-arrow-up"></i></button>
				<button type="button" class="btn btn-outline-secondary" data-tu="zurueck" title="nach hinten"><i class="fas fa-arrow-down"></i></button>
				<button type="button" class="btn btn-outline-secondary" data-tu="kopie" title="verdoppeln"><i class="fas fa-clone"></i></button>
				<button type="button" class="btn btn-outline-danger" data-tu="weg" title="löschen"><i class="fas fa-trash"></i></button></div></div>`;

		// Inhalt
		let c = '<div class="row g-2">';
		if (['d_text', 'd_taste', 'd_schalter', 'd_regler', 'd_seite', 'd_stepper', 'd_led'].includes(t)) c += feld(t === 'd_text' ? 'Text (mit Quelle: {wert} = Wert)' : t === 'd_led' ? 'Text (immer)' : 'Beschriftung', t === 'd_text' ? `<textarea class="form-control form-control-sm" rows="2" data-k="text">${esc(e.text || '')}</textarea>` : inp('text', e.text));
		if (t === 'd_led') c += feld('Text wenn an', inp('text_an', e.text_an), 6) + feld('Text wenn aus', inp('text_aus', e.text_aus), 6);
		if (['d_taste', 'd_schalter', 'd_seite'].includes(t)) c += feld('Icon', sel('icon', e.icon, ICON_OPT), 6);
		if (['d_wert', 'd_bogen', 'd_diagramm'].includes(t)) c += feld('Titel', inp('titel', e.titel), 6);
		if (['d_wert', 'd_bogen', 'd_diagramm', 'd_balken', 'd_regler', 'd_stepper'].includes(t)) c += feld('Einheit', inp('einheit', e.einheit), 3) + feld('Nachkomma', sel('dezimal', e.dezimal ?? -1, [[-1, 'auto'], [0, '0'], [1, '1'], [2, '2']]), 3);
		if (['d_regler', 'd_balken', 'd_bogen', 'd_stepper', 'd_diagramm'].includes(t)) c += feld('Min', inp('min', e.min ?? (t === 'd_diagramm' ? '' : 0), 'number', t === 'd_diagramm' ? 'placeholder="auto"' : ''), 4) + feld('Max', inp('max', e.max ?? (t === 'd_diagramm' ? '' : 100), 'number', t === 'd_diagramm' ? 'placeholder="auto"' : ''), 4);
		if (t === 'd_stepper') c += feld('Schritt', inp('schritt', e.schritt ?? 1, 'number', 'step="0.1"'), 4) + feld('Startwert', inp('start', e.start ?? '', 'number', 'step="0.1"'), 4);
		if (t === 'd_diagramm') c += feld('Punkte', inp('punkte', e.punkte ?? 60, 'number', 'min="5" max="240"'), 4);
		if (t === 'd_wert') c += feld('Format (optional, z. B. „Tür: {wert}“)', inp('format', e.format));
		if (t === 'd_uhr') c += feld('Anzeige', sel('format', e.format || 'uhr', [['uhr', 'Uhrzeit'], ['sekunden', 'Uhrzeit mit Sekunden'], ['datum', 'Datum'], ['beides', 'Uhrzeit + Datum']]), 6);
		if (t === 'd_seite') c += feld('Ziel-Seite', sel('ziel', e.ziel ?? 0, D.seiten.map((s, i) => [i, (i + 1) + ': ' + s.titel])), 6);
		if (t === 'd_wetter') c += feld('Ort (Anzeige)', `<div class="input-group input-group-sm"><input class="form-control" data-k="ort" value="${esc(e.ort || '')}"><button type="button" class="btn btn-outline-secondary" data-ort-suchen><i class="fas fa-search"></i> Ort suchen</button></div>`) +
			feld('Breitengrad', inp('breite', e.breite, 'number', 'step="0.001"'), 6) + feld('Längengrad', inp('laenge', e.laenge, 'number', 'step="0.001"'), 6) + '<div class="col-12 form-text">Wetter von Open-Meteo (kostenlos, ohne Anmeldung), alle 15 Minuten. Panel braucht Internet.</div>';
		if (t === 'd_bild') c += feld('Bild', `<input type="file" accept="image/*" class="form-control form-control-sm" data-bild-ersetzen><div class="form-text">${e.datei ? esc(e.datei) : 'noch kein Bild'}</div>`);
		c += '</div>';
		h += abschnitt('inhalt', 'Inhalt', c);

		// Aktion mit Geräte-Assistent
		const mitAktion = ['d_taste', 'd_schalter', 'd_regler', 'd_stepper', 'd_flaeche', 'd_bild', 'd_text', 'd_led'].includes(t);
		const passend = Object.keys(GERAETE).filter((g) => !GERAETE[g].nichtDirekt && geraetFunktionen(g, t).length);
		if (mitAktion || ['d_wert', 'd_bogen', 'd_balken', 'd_diagramm'].includes(t)) {
			const st = e.geraet && GERAETE[e.geraet.id] ? e.geraet : null;
			let g = `<label class="form-label small mb-0">Gerät</label><select class="form-select form-select-sm mb-2" data-eg="id"><option value="">– eigene Einstellung (siehe unten) –</option>${passend.map((k) => `<option value="${k}"${st && st.id === k ? ' selected' : ''}>${esc(GERAETE[k].name)}</option>`).join('')}</select>`;
			if (st) {
				const fn = geraetFunktionen(st.id, t);
				g += `<div class="row g-1 mb-2">${geraetFelder(st.id, st, 'eg')}</div><label class="form-label small mb-0">Funktion</label>
					<select class="form-select form-select-sm mb-2" data-eg="f">${fn.map(([k, f]) => `<option value="${k}"${k === st.f ? ' selected' : ''}>${esc(f.name)}</option>`).join('')}</select>
					<button type="button" class="btn btn-sm btn-primary w-100" data-eg-anwenden><i class="fas fa-check"></i> Übernehmen</button><p class="small mt-1 mb-0" data-eg-meld></p>`;
			} else g += '<div class="form-text">Gerät wählen = Adressen, Befehle und Statusabfrage werden automatisch eingetragen.</div>';
			h += abschnitt('geraet', 'Gerät steuern / anzeigen', g);
		}
		if (mitAktion) {
			let x = `<div class="row g-2">` + feld('Was passiert?', sel('aktion.typ', a.typ, [['keine', 'nichts'], ['gpio', 'GPIO / Relais schalten'], ['mqtt', 'MQTT-Nachricht senden'], ['http', 'HTTP-Adresse aufrufen'], ['seite', 'zu Seite wechseln'], ['befehl', 'Panel-Befehl']]));
			if (a.typ === 'gpio') {
				x += feld('Pin', sel('aktion.pin', a.pin ?? 25, PIN_OPT.filter(([p]) => p < 34)), 6);
				if (['d_taste', 'd_bild', 'd_flaeche', 'd_text', 'd_led'].includes(t)) x += feld('Schalten', sel('aktion.wert', a.wert || 'umschalten', [['umschalten', 'umschalten'], ['an', 'einschalten'], ['aus', 'ausschalten']]), 6);
			} else if (a.typ === 'mqtt') {
				x += feld('Topic', inp('aktion.topic', a.topic, 'text', 'placeholder="z. B. cmnd/tasmota_1/POWER"'));
				if (t === 'd_schalter') x += feld('Nachricht „an“', inp('aktion.payload_an', a.payload_an ?? 'ON'), 6) + feld('Nachricht „aus“', inp('aktion.payload_aus', a.payload_aus ?? 'OFF'), 6);
				else x += feld('Nachricht', inp('aktion.payload', a.payload ?? (['d_regler', 'd_stepper'].includes(t) ? '{wert}' : '1')), 8);
				x += `<div class="col-4 d-flex align-items-end"><div class="form-check small"><input class="form-check-input" type="checkbox" data-k="aktion.retain" ${a.retain ? 'checked' : ''} id="kwd-ret"><label class="form-check-label" for="kwd-ret">retain</label></div></div>`;
			} else if (a.typ === 'http') {
				x += feld('Methode', sel('aktion.methode', a.methode || 'GET', [['GET', 'GET'], ['POST', 'POST'], ['PUT', 'PUT']]), 4);
				if (t === 'd_schalter') x += feld('Adresse', inp('aktion.url', a.url, 'text', 'placeholder="für an und aus gleich"')) + feld('Adresse „an“ (optional)', inp('aktion.url_an', a.url_an)) + feld('Adresse „aus“ (optional)', inp('aktion.url_aus', a.url_aus));
				else x += feld('Adresse', inp('aktion.url', a.url, 'text', 'placeholder="http://192.168.1.60/…"'));
				if (a.methode && a.methode !== 'GET') x += t === 'd_schalter' ? feld('Inhalt „an“', inp('aktion.body_an', a.body_an), 6) + feld('Inhalt „aus“', inp('aktion.body_aus', a.body_aus), 6) : feld('Inhalt (Body)', inp('aktion.body', a.body));
			} else if (a.typ === 'seite') {
				x += feld('Ziel-Seite', sel('aktion.ziel', a.ziel ?? 0, D.seiten.map((s, i) => [i, (i + 1) + ': ' + s.titel])), 8);
			} else if (a.typ === 'befehl') {
				const bf = (a.befehl && a.befehl.aktion) || 'helligkeit';
				x += feld('Befehl', sel('aktion.befehl.aktion', bf, [['helligkeit', 'Helligkeit setzen'], ['schlafen', 'Display aus (Schoner)'], ['wecken', 'Display an'], ['sperren', 'Panel sperren (PIN)'], ['neu_laden', 'Design neu laden'], ['update', 'Update suchen/installieren'], ['neustart', 'Neustart']]), 8);
				if (bf === 'helligkeit' && !['d_regler', 'd_stepper'].includes(t)) x += feld('Wert %', inp('aktion.befehl.wert', a.befehl && a.befehl.wert != null ? a.befehl.wert : 50, 'number', 'min="5" max="100"'), 4);
			}
			if (a.typ === 'mqtt' || a.typ === 'http') x += '<div class="col-12 form-text">Platzhalter: <code>{wert}</code> Wert, <code>{wert255}</code>/<code>{wert254}</code> Wert auf 0–255/1–254, <code>{an}</code> true/false, <code>{AN}</code> ON/OFF, <code>{an01}</code> 1/0.</div>';
			x += '</div>';
			h += abschnitt('aktion', `Aktion beim ${['d_regler', 'd_stepper'].includes(t) ? 'Ändern' : 'Antippen'} <span class="text-muted fw-normal">(Details)</span>`, x, !e.geraet);
		}
		if (['d_text', 'd_schalter', 'd_regler', 'd_wert', 'd_balken', 'd_bogen', 'd_diagramm', 'd_led', 'd_stepper'].includes(t)) {
			let x = `<div class="row g-2">` + feld('Woher kommt der Wert?', sel('quelle.typ', q.typ || '', [['', ['d_schalter', 'd_regler'].includes(t) ? (a.typ === 'gpio' ? 'vom geschalteten Pin' : 'keine (nur merken)') : 'keine'], ['mqtt', 'MQTT-Topic'], ['http', 'HTTP-Abfrage (Gerät im Netz)'], ['gpio', 'GPIO-Pin (Eingang/Ausgang/Analog)']]));
			if (q.typ === 'mqtt') x += feld('Topic', inp('quelle.topic', q.topic, 'text', 'placeholder="z. B. stat/tasmota_1/POWER"')) + feld('JSON-Schlüssel (optional, z. B. AM2301.Temperature)', inp('quelle.schluessel', q.schluessel));
			if (q.typ === 'http') x += feld('Adresse', inp('quelle.url', q.url, 'text', 'placeholder="http://192.168.1.60/status"')) + feld('JSON-Schlüssel', inp('quelle.schluessel', q.schluessel), 8) + feld('alle … Sek.', inp('quelle.intervall', q.intervall ?? 10, 'number', 'min="2"'), 4);
			if (q.typ === 'gpio') x += feld('Pin', sel('quelle.pin', q.pin ?? 34, PIN_OPT), 6);
			if (['d_wert', 'd_bogen', 'd_balken', 'd_diagramm', 'd_regler'].includes(t)) x += feld('Umrechnen × (optional)', inp('umrechnung', e.umrechnung ?? '', 'number', 'step="0.0001" placeholder="1"'), 6);
			if (['d_schalter', 'd_led'].includes(t)) x += '<div class="col-12 form-text">An = 1, on, an, true, ein, open, armed.</div>';
			x += '</div>';
			h += abschnitt('quelle', 'Anzeige-Wert (Quelle) <span class="text-muted fw-normal">(Details)</span>', x, !e.geraet);
		}

		// Aussehen
		let x = '<div class="row g-2">';
		if (['d_text', 'd_taste', 'd_schalter', 'd_wert', 'd_uhr', 'd_seite', 'd_led', 'd_stepper', 'd_bogen'].includes(t)) x += feld('Schrift', sel('schrift', e.schrift || (['d_wert', 'd_uhr'].includes(t) ? 28 : 20), SCHRIFT), 6);
		if (['d_text', 'd_taste', 'd_schalter', 'd_wert', 'd_uhr', 'd_seite'].includes(t)) x += feld('Ausrichtung', sel('ausrichtung', e.ausrichtung || 'mitte', [['links', 'links'], ['mitte', 'mittig'], ['rechts', 'rechts']]), 6);
		x += feld('Hintergrund', farbFeld('farbe', e.farbe), 6) + feld('Textfarbe', farbFeld('textfarbe', e.textfarbe), 6);
		if (['d_schalter', 'd_regler', 'd_balken', 'd_bogen', 'd_diagramm', 'd_stepper', 'd_led'].includes(t)) x += feld(t === 'd_schalter' || t === 'd_led' ? 'Farbe wenn an' : 'Akzentfarbe', farbFeld('farbe_an', e.farbe_an), 6);
		if (t === 'd_led') x += feld('Farbe wenn aus', farbFeld('farbe_aus', e.farbe_aus), 6);
		x += feld('Ecken rund', inp('radius', e.radius ?? '', 'number', 'min="0" max="200" placeholder="auto"'), 3) + feld('Rahmen', inp('rahmen', e.rahmen ?? 0, 'number', 'min="0" max="20"'), 3);
		if (e.rahmen) x += feld('Rahmenfarbe', farbFeld('rahmenfarbe', e.rahmenfarbe), 6);
		x += '</div>';
		h += abschnitt('aussehen', 'Aussehen', x, false);

		// Position
		x = `<div class="row g-2 mb-2">${feld('X', inp('x', e.x, 'number'), 3)}${feld('Y', inp('y', e.y, 'number'), 3)}${feld('Breite', inp('b', e.b, 'number'), 3)}${feld('Höhe', inp('h', e.h, 'number'), 3)}</div>
			<div class="btn-group btn-group-sm w-100" role="group" aria-label="Ausrichten">
				<button type="button" class="btn btn-outline-secondary" data-ausr="links" title="links bündig"><i class="fas fa-align-left"></i></button>
				<button type="button" class="btn btn-outline-secondary" data-ausr="hmitte" title="waagrecht mittig"><i class="fas fa-align-center"></i></button>
				<button type="button" class="btn btn-outline-secondary" data-ausr="rechts" title="rechts bündig"><i class="fas fa-align-right"></i></button>
				<button type="button" class="btn btn-outline-secondary" data-ausr="oben" title="oben"><i class="fas fa-arrow-up"></i></button>
				<button type="button" class="btn btn-outline-secondary" data-ausr="vmitte" title="senkrecht mittig"><i class="fas fa-arrows-alt-v"></i></button>
				<button type="button" class="btn btn-outline-secondary" data-ausr="unten" title="unten"><i class="fas fa-arrow-down"></i></button>
				<button type="button" class="btn btn-outline-secondary" data-ausr="breit" title="volle Breite"><i class="fas fa-arrows-alt-h"></i></button>
			</div>`;
		h += abschnitt('position', 'Position &amp; Größe', x, false);
		ziel.innerHTML = h;
	}
	$('eigenschaften').addEventListener('toggle', (ev) => { const d = ev.target.closest && ev.target.closest('[data-abschnitt]'); if (d) abschnittOffen[d.dataset.abschnitt] = d.open; }, true);
	// Geräte-Assistent am Element
	$('eigenschaften').addEventListener('input', (ev) => {
		const f = ev.target, e = P().elemente[auswahl];
		if (!e) return;
		if (f.dataset.eg === 'id') {
			if (!f.value) delete e.geraet;
			else { const fn = geraetFunktionen(f.value, e.typ); e.geraet = { id: f.value, p: {}, f: fn[0] ? fn[0][0] : '' }; }
			merken(); eigenschaften();
		} else if (f.dataset.eg === 'f' && e.geraet) { e.geraet.f = f.value; merken(); }
		else if (f.dataset.egFeld && e.geraet) { e.geraet.p[f.dataset.egFeld] = f.value; merken(); }
	});
	$('eigenschaften').addEventListener('click', async (ev) => {
		const e = P().elemente[auswahl];
		if (!e) return;
		const meldEl = () => $('eigenschaften').querySelector('[data-eg-meld]');
		const kn = ev.target.closest('[data-eg-knopf]');
		if (kn && e.geraet) {
			try { const t = await hueKnopf(kn.dataset.egKnopf, e.geraet); merken(); eigenschaften(); meldEl().innerHTML = '<span class="text-success">' + esc(t) + '</span>'; }
			catch (err) { meldEl().innerHTML = '<span class="text-danger">' + esc(err.message) + '</span>'; }
			return;
		}
		if (ev.target.closest('[data-eg-anwenden]') && e.geraet) {
			try {
				const { F, p, daten } = geraetDaten(e.geraet);
				if (F.gruppe) throw new Error('Diese Funktion fügt mehrere Tasten ein – bitte links unter „Geräte“ verwenden.');
				const behalten = { x: e.x, y: e.y, b: e.b, h: e.h, text: e.text, titel: e.titel, icon: e.icon };
				delete e.aktion; delete e.quelle; delete e.umrechnung;
				Object.assign(e, daten, Object.fromEntries(Object.entries(behalten).filter(([, v]) => v != null && v !== '')));
				e.geraet.p = p;
				merken(); zeichnen(); eigenschaften();
				meldEl().innerHTML = '<span class="text-success">Übernommen ✓</span>';
			} catch (err) { meldEl().innerHTML = '<span class="text-danger">' + esc(err.message) + '</span>'; }
			return;
		}
		const au = ev.target.closest('[data-ausr]');
		if (au) {
			const w = W(), nh = nutzH(), m = 8;
			({ links: () => (e.x = m), hmitte: () => (e.x = snap((w - e.b) / 2)), rechts: () => (e.x = w - e.b - m), oben: () => (e.y = m), vmitte: () => (e.y = snap((nh - e.h) / 2)), unten: () => (e.y = nh - e.h - m), breit: () => { e.x = m; e.b = w - 2 * m; } })[au.dataset.ausr]();
			begrenzen(e);
			merken(); zeichnen(); eigenschaften();
			return;
		}
		if (ev.target.closest('[data-ort-suchen]')) {
			const name = e.ort || '';
			try {
				const r = await fetch('https://geocoding-api.open-meteo.com/v1/search?count=1&language=de&name=' + encodeURIComponent(name)).then((x) => x.json());
				const o = r.results && r.results[0];
				if (!o) throw new Error('Ort „' + name + '“ nicht gefunden.');
				e.breite = +o.latitude.toFixed(3); e.laenge = +o.longitude.toFixed(3); e.ort = o.name;
				merken(); eigenschaften();
				meld('Ort gefunden: ' + o.name + (o.admin1 ? ', ' + o.admin1 : ''), 'ok');
			} catch (err) { meld(err.message, 'fehler'); }
		}
	});

	function setzeWert(e, k, v) {
		const teile = k.split('.');
		let o = e;
		for (let i = 0; i < teile.length - 1; i++) { if (typeof o[teile[i]] !== 'object' || !o[teile[i]]) o[teile[i]] = {}; o = o[teile[i]]; }
		const last = teile[teile.length - 1];
		if (v === '' || v == null) delete o[last]; else o[last] = v;
	}
	const ZAHLEN = new Set(['x', 'y', 'b', 'h', 'schrift', 'radius', 'rahmen', 'min', 'max', 'dezimal', 'ziel', 'punkte', 'aktion.pin', 'aktion.ziel', 'quelle.pin', 'quelle.intervall', 'aktion.befehl.wert']);
	const KOMMA = new Set(['schritt', 'start', 'breite', 'laenge', 'umrechnung']);
	$('eigenschaften').addEventListener('input', (ev) => {
		const f = ev.target, k = f.dataset.k, e = P().elemente[auswahl];
		if (!k || !e) return;
		let v = f.type === 'checkbox' ? f.checked : f.value;
		if (ZAHLEN.has(k) && v !== '') v = parseInt(v, 10) || 0;
		if (KOMMA.has(k) && v !== '') v = parseFloat(v) || 0;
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
			if (e[k]) delete e[k]; else e[k] = k === 'textfarbe' ? '#E8EAED' : k === 'farbe_an' ? '#F5A623' : k === 'farbe_aus' ? '#3A3F4B' : '#1C2029';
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
	tab('elemente').addEventListener('click', (ev) => {
		const b = ev.target.closest('[data-typ]');
		if (!b) return;
		const T = TYPEN[b.dataset.typ];
		if (b.dataset.typ === 'd_bild') { $('bild-datei').click(); return; }
		einfuegen({ typ: b.dataset.typ, b: T.b, h: T.h, ...JSON.parse(JSON.stringify(T.neu)) });
		merken(); zeichnen(); eigenschaften();
	});
	tab('vorlagen').addEventListener('click', (ev) => {
		const b = ev.target.closest('[data-vorlage],[data-seitenvorlage]');
		if (!b) return;
		if (b.dataset.vorlage != null) {
			const v = VORLAGEN[b.dataset.vorlage];
			const hoehe = Math.max(...v.el.map((e) => (e.y || 0) + e.h)), breite = Math.max(...v.el.map((e) => (e.x || 0) + e.b));
			const p = freiePos(Math.min(breite, W()), Math.min(hoehe, nutzH()));
			const start = P().elemente.length;
			v.el.forEach((e) => einfuegen({ ...e, x: p.x + (e.x || 0), y: p.y + (e.y || 0) }));
			auswahl = start;
			meld('Vorlage „' + v.name + '“ eingefügt. Adressen/Topics rechts anpassen.', 'ok');
		} else {
			const v = SEITEN_VORLAGEN[b.dataset.seitenvorlage];
			const s = v.seite(W(), nutzH());
			s.elemente.forEach((e) => { e.x = snap(e.x); e.y = snap(e.y); e.b = snap(e.b); });
			if (P().elemente.length) { D.seiten.push(s); seite = D.seiten.length - 1; }
			else { s.hintergrund = P().hintergrund; D.seiten[seite] = s; }
			s.elemente.forEach(begrenzen);
			auswahl = null;
		}
		merken(); zeichnen(); eigenschaften();
	});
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

	// ---------------- Rückgängig ----------------
	function zuruecknehmen(vor) {
		const von = vor ? vorListe : zurueckListe, nach = vor ? zurueckListe : vorListe;
		if (!von.length) return;
		nach.push(letzter);
		letzter = von.pop();
		D = Object.assign(leer(), JSON.parse(letzter), { bilder: D.bilder });
		seite = Math.min(seite, D.seiten.length - 1);
		auswahl = null;
		letzteZeit = 0;
		try { localStorage.setItem(SPEICHER, JSON.stringify(D)); } catch {}
		zeichnen(); eigenschaften();
	}
	$('rueck').onclick = () => zuruecknehmen(false);
	$('vor').onclick = () => zuruecknehmen(true);
	document.addEventListener('keydown', (ev) => {
		if (!(ev.ctrlKey || ev.metaKey) || /INPUT|TEXTAREA|SELECT/.test(document.activeElement.tagName)) return;
		const k = ev.key.toLowerCase();
		if (k === 'z' && !ev.shiftKey) { ev.preventDefault(); zuruecknehmen(false); }
		else if (k === 'y' || (k === 'z' && ev.shiftKey)) { ev.preventDefault(); zuruecknehmen(true); }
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

	geraeteTab();
	zeichnen();
	eigenschaften();
})();
