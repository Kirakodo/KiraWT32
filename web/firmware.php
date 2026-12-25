<?php
/* KiraWT32: reicht Skripte, Stil und Firmware von GitHub Pages über devsven.de durch (gleiches Prinzip wie bei ThinkKira).
   Liegt auf dem Server unter /_scripts/php/keylink/wt32/firmware.php. So bleibt die Sicherheitsregel der Website (CSP) unverändert.
   Aufrufe: ?datei=<Pfad aus der festen Liste>   ?ort=<Ortsname> (Koordinaten für das Wetter im Designer) */
const KW_QUELLE = 'https://kirakodo.github.io/KiraWT32/';
const KW_TEXT = ['kirawt32.js' => 'text/javascript; charset=utf-8', 'designer.js' => 'text/javascript; charset=utf-8',
	'esptool/esptool.js' => 'text/javascript; charset=utf-8', 'kirawt32.css' => 'text/css; charset=utf-8',
	'firmware/versionen.json' => 'application/json; charset=utf-8'];

function kw_ende($code, $text)
{
	http_response_code($code);
	header('Content-Type: text/plain; charset=utf-8');
	header('Cache-Control: no-store');
	exit($text);
}
function kw_holen($url, $timeout)
{
	$c = curl_init($url);
	curl_setopt_array($c, [CURLOPT_RETURNTRANSFER => true, CURLOPT_CONNECTTIMEOUT => 5, CURLOPT_TIMEOUT => $timeout,
		CURLOPT_FOLLOWLOCATION => false, CURLOPT_USERAGENT => 'KiraWT32-Keylink']);
	$daten = curl_exec($c);
	$code = (int)curl_getinfo($c, CURLINFO_HTTP_CODE);
	return [$daten === false ? 0 : $code, (string)$daten];
}
if (!in_array($_SERVER['REQUEST_METHOD'] ?? '', ['GET', 'HEAD'], true)) kw_ende(405, 'Nur GET');
header('X-Content-Type-Options: nosniff');

if (isset($_GET['ort'])) {
	$ort = is_string($_GET['ort']) ? trim($_GET['ort']) : '';
	if ($ort === '' || strlen($ort) > 100) kw_ende(400, 'Ort fehlt');
	[$code, $daten] = kw_holen('https://geocoding-api.open-meteo.com/v1/search?count=1&language=de&name=' . rawurlencode($ort), 8);
	if ($code !== 200) kw_ende(502, 'Ortssuche nicht erreichbar');
	header('Content-Type: application/json; charset=utf-8');
	header('Cache-Control: no-store');
	exit($daten);
}

$datei = is_string($_GET['datei'] ?? null) ? $_GET['datei'] : '';
if (isset(KW_TEXT[$datei])) $typ = KW_TEXT[$datei];
elseif (preg_match('#^firmware/(v/\d{1,3}\.\d{1,3}\.\d{1,3}/)?(manifest\.json|(?:bootloader|partitions)(?:-16mb)?\.bin|boot_app0\.bin|kirawt32(?:-16mb)?-(?:ota|full)\.bin)\z#', $datei, $t))
	$typ = $t[2] === 'manifest.json' ? 'application/json; charset=utf-8' : 'application/octet-stream';
else kw_ende(404, 'Unbekannte Datei');

// Skripte und Stil 5 Minuten zwischenspeichern, Firmware und Versionen immer frisch
$puffer = strpos($datei, 'firmware/') === 0 ? '' : sys_get_temp_dir() . '/kirawt32_' . md5(__FILE__ . $datei);
$daten = '';
if ($puffer !== '' && is_file($puffer) && time() - filemtime($puffer) < 300) $daten = (string)@file_get_contents($puffer);
if ($daten === '') {
	[$code, $daten] = kw_holen(KW_QUELLE . $datei, 60);
	if ($code === 200 && $daten !== '') {
		if ($puffer !== '') @file_put_contents($puffer, $daten, LOCK_EX);
	} elseif ($puffer !== '' && is_file($puffer)) $daten = (string)@file_get_contents($puffer);  // GitHub gestört: letzter Stand
	else kw_ende($code === 404 ? 404 : 502, 'GitHub liefert die Datei gerade nicht');
}
header('Content-Type: ' . $typ);
header('Cache-Control: ' . ($puffer !== '' ? 'public, max-age=300' : 'no-store'));
header('Content-Length: ' . strlen($daten));
echo $daten;
