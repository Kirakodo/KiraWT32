<?php
/* Gemeinsame Hilfen für die KiraWT32-Bereiche (Datei mit _ = wird nicht als eigene Karte gezeigt).
   Öffentliche Dateien (Firmware, Installer, Skript) liegen unter /firmware/WT32/. */
if (!function_exists('kw_pfad')) {
	function kw_pfad($datei = '')
	{
		// SUBPAGES/keylink/WT32 -> drei Ebenen hoch = Webroot
		return dirname(__DIR__, 3) . '/firmware/WT32/' . $datei;
	}
	function kw_url($datei)
	{
		return '/firmware/WT32/' . $datei . '?v=' . (int)@filemtime(kw_pfad($datei));
	}
	function kw_version()
	{
		return trim((string)@file_get_contents(kw_pfad('version.txt'))) ?: 'unbekannt';
	}
	function kw_kopf()
	{
		static $fertig = false;
		if ($fertig) return '';
		$fertig = true;
		return '<link rel="stylesheet" href="' . htmlspecialchars(kw_url('kirawt32.css')) . '">'
			. '<script defer src="' . htmlspecialchars(kw_url('kirawt32.js')) . '"></script>';
	}
}
