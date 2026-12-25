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
		$v = (int)(time() / 600);   // höchstens 10 Minuten alter Cache
		return '<link rel="stylesheet" href="' . kw_basis() . 'kirawt32.css&amp;v=' . $v . '">'
			. '<script defer src="' . kw_basis() . 'kirawt32.js&amp;v=' . $v . '"></script>';
	}
}
