<?php
/* KeyLink-Bereich „Designer“: eigenes Design für die Standard-Firmware (ohne Home Assistant) erstellen
   und per USB oder WLAN aufs Panel übertragen. Die Oberfläche baut designer.js (GitHub Pages) auf,
   damit Verbesserungen ohne neue PHP-Datei ankommen. */
require_once __DIR__ . '/_kw.php';
echo kw_kopf();
$v = (int)(time() / 600);
?>
<div class="kw" id="kw-designer">
	<h2><i class="fas fa-pencil-ruler"></i> Designer</h2>
	<p class="text-muted">Wird geladen …</p>
</div>
<script defer src="<?= kw_basis() ?>designer.js&amp;v=<?= $v ?>"></script>
