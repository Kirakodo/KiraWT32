<?php
/* Gemeinsame Hilfen für die KiraWT32-Bereiche (Datei mit _ = wird nicht als eigene Karte gezeigt).
   Firmware, Installer und Skripte kommen von GitHub Pages (Build aus github.com/Kirakodo/KiraWT32) über
   /_scripts/php/keylink/wt32/firmware.php. _update.php meldet geänderte PHP-Dateien im Log. */
@include_once __DIR__ . '/_update.php';
if (!function_exists('kw_basis')) {
	function kw_basis()
	{
		return '/_scripts/php/keylink/wt32/firmware.php?datei=';
	}
	function kw_kopf()
	{
		static $fertig = false;
		if ($fertig) return '';
		$fertig = true;
		// Nacheinander laden und bei Fehlern wiederholen: Der Webserver lehnt gleichzeitige Abrufe manchmal kurz ab (503)
		return <<<'HTML'
<script>
window.kwLade = window.kwLade || (function () {
	var kette = new Promise(function (ok) { document.readyState === 'loading' ? document.addEventListener('DOMContentLoaded', ok) : ok(); });
	return function (url) {
		kette = kette.then(function () { return new Promise(function (weiter) {
			var n = 0;
			(function los() {
				var css = /\.css(&|$)/.test(url), e = document.createElement(css ? 'link' : 'script'), u = url + (n ? '&n=' + n : '');
				if (css) { e.rel = 'stylesheet'; e.href = u; } else e.src = u;
				e.onload = weiter;
				e.onerror = function () { e.remove(); if (++n < 8) setTimeout(los, 400 * n); else weiter(); };
				document.head.appendChild(e);
			})();
		}); });
	};
})();
</script>
HTML
			. kw_lade('kirawt32.css') . kw_lade('kirawt32.js');
	}
	function kw_lade($datei)
	{
		$v = (int)(time() / 600);   // höchstens 10 Minuten alter Cache
		return '<script>kwLade(' . json_encode(kw_basis() . $datei . '&v=' . $v, JSON_UNESCAPED_SLASHES | JSON_HEX_TAG) . ')</script>';
	}
}
