<?php
/* Selbst-Update für den KeyLink-Bereich WT32 (Datei mit _ = keine eigene Karte).
   Holt höchstens alle 10 Minuten keylink/_dateien.txt (Prüfsummen) von raw.githubusercontent.com (Kirakodo/KiraWT32, main)
   und lädt geänderte Dateien. Keine GitHub-API, daher kein Abruf-Limit.
   Schreibt NUR in diesen Ordner. Vorher wird die alte Datei in _sicherung/ abgelegt.
   Es wird nie etwas gelöscht. Andere Bereiche der Website werden nicht angefasst.
   Wird von _kw.php geladen, also bei jedem Aufruf einer WT32-Karte. */
if (!function_exists('kw_update')) {
	define('KW_UPDATE_QUELLE', 'https://raw.githubusercontent.com/Kirakodo/KiraWT32/main/keylink/');
	// Nur diese Dateien dürfen aktualisiert werden. Neue Dateien kommen nur per Hand dazu.
	define('KW_UPDATE_ERLAUBT', ['Loader.php', 'Konfigurator.php', 'Designer.php', 'Layout.php', '_kw.php', '_update.php']);

	function kw_update_holen($url)
	{
		if (!ini_get('allow_url_fopen') && function_exists('curl_init')) {
			$c = curl_init($url);
			curl_setopt_array($c, [
				CURLOPT_RETURNTRANSFER => true,
				CURLOPT_TIMEOUT => 4,
				CURLOPT_FOLLOWLOCATION => true,
				CURLOPT_HTTPHEADER => ['User-Agent: KiraWT32-Keylink', 'Accept: */*'],
			]);
			$daten = curl_exec($c);
			$code = (int)curl_getinfo($c, CURLINFO_HTTP_CODE);
			curl_close($c);
			return ($daten !== false && $code === 200) ? $daten : false;
		}
		$ctx = stream_context_create([
			'http' => [
				'timeout' => 4,
				'ignore_errors' => true,
				'header' => "User-Agent: KiraWT32-Keylink\r\nAccept: */*\r\n",
			],
		]);
		$daten = @file_get_contents($url, false, $ctx);
		if ($daten === false) return false;
		$code = 0;
		if (isset($http_response_header[0]) && preg_match('#\s(\d{3})\s#', $http_response_header[0], $m)) $code = (int)$m[1];
		return $code === 200 ? $daten : false;
	}

	function kw_update_log($text)
	{
		@file_put_contents(__DIR__ . '/_update.log', date('Y-m-d H:i:s') . ' ' . $text . "\n", FILE_APPEND | LOCK_EX);
	}

	function kw_update($erzwingen = false)
	{
		$dir = __DIR__;
		$stand_datei = $dir . '/_update.json';
		$stand = @json_decode((string)@file_get_contents($stand_datei), true);
		if (!is_array($stand)) $stand = ['geprueft' => 0, 'dateien' => []];

		if (!$erzwingen && time() - (int)$stand['geprueft'] < 600) return;

		// Sperre, damit nicht zwei Aufrufe gleichzeitig aktualisieren
		$sperre = @fopen($dir . '/_update.lock', 'c');
		if (!$sperre || !flock($sperre, LOCK_EX | LOCK_NB)) return;

		$stand['geprueft'] = time();
		@file_put_contents($stand_datei, json_encode($stand, JSON_PRETTY_PRINT));

		// Dateiliste mit Prüfsummen (wird von GitHub Actions gepflegt), ohne GitHub-API und deren Abruf-Limit
		$liste = kw_update_holen(KW_UPDATE_QUELLE . '_dateien.txt');
		if ($liste === false || !preg_match_all('/^([0-9a-f]{40})\s+(\S+)\s*$/m', $liste, $treffer, PREG_SET_ORDER)) {
			kw_update_log('Dateiliste nicht erreichbar, nächster Versuch in 10 Minuten.');
			flock($sperre, LOCK_UN);
			return;
		}

		foreach ($treffer as $t) {
			$sha = $t[1];
			$name = $t[2];
			// nur die festen Dateien dieses Bereichs, nichts anderes (keine neuen Dateien, keine Pfade)
			if (!in_array($name, KW_UPDATE_ERLAUBT, true)) continue;
			if (($stand['dateien'][$name] ?? '') === $sha && is_file("$dir/$name")) continue;

			$inhalt = kw_update_holen(KW_UPDATE_QUELLE . rawurlencode($name));
			if ($inhalt === false || $inhalt === '') {
				kw_update_log("Laden fehlgeschlagen: $name");
				continue;
			}
			// Git-Blob-Prüfsumme kontrollieren, damit nur vollständige Dateien geschrieben werden
			if (sha1('blob ' . strlen($inhalt) . "\0" . $inhalt) !== $sha) {
				kw_update_log("Prüfsumme falsch, übersprungen: $name");
				continue;
			}
			if (is_file("$dir/$name") && @file_get_contents("$dir/$name") === $inhalt) {
				$stand['dateien'][$name] = $sha;
				continue;
			}
			if (is_file("$dir/$name")) {
				$sich = $dir . '/_sicherung/' . date('Y-m-d_His');
				@mkdir($sich, 0755, true);
				@copy("$dir/$name", "$sich/$name");
			}
			$tmp = "$dir/.$name.neu";
			if (@file_put_contents($tmp, $inhalt) === strlen($inhalt) && @rename($tmp, "$dir/$name")) {
				$stand['dateien'][$name] = $sha;
				kw_update_log("Aktualisiert: $name");
			} else {
				@unlink($tmp);
				kw_update_log("Schreiben fehlgeschlagen: $name");
			}
		}

		@file_put_contents($stand_datei, json_encode($stand, JSON_PRETTY_PRINT));
		flock($sperre, LOCK_UN);
		fclose($sperre);
	}
}
kw_update();
