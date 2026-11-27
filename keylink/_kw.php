<?php
/* Gemeinsame Hilfen für die KiraWT32-Bereiche (Datei mit _ = wird nicht als eigene Karte gezeigt).
   Firmware, Installer und Skripte kommen von GitHub Pages (Build aus github.com/Kirakodo/KiraWT32),
   auf devsven.de liegen nur diese PHP-Dateien. */
if (!function_exists('kw_basis')) {
	function kw_basis()
	{
		return 'https://kirakodo.github.io/KiraWT32/';
	}
	function kw_kopf()
	{
		static $fertig = false;
		if ($fertig) return '';
		$fertig = true;
		$v = (int)(time() / 600);   // höchstens 10 Minuten alter Cache
		return '<link rel="stylesheet" href="' . kw_basis() . 'kirawt32.css?v=' . $v . '">'
			. '<script defer src="' . kw_basis() . 'kirawt32.js?v=' . $v . '"></script>';
	}
}
