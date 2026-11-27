<?php
/* KeyLink-Bereich „Loader“: Firmware per USB im Browser installieren (ESP Web Tools, Firmware von GitHub Pages). */
require_once __DIR__ . '/_kw.php';
echo kw_kopf();
?>
<script type="module" src="<?= kw_basis() ?>esp-web-tools/install-button.js"></script>
<div class="kw">
	<h2><i class="fas fa-microchip"></i> Firmware installieren</h2>
	<p class="kw-leise">KiraWT32 für das WT32-SC01 · aktuelle Version <strong data-kw="version">…</strong> · <a href="https://github.com/Kirakodo/KiraWT32" target="_blank" rel="noopener">GitHub</a></p>

	<div class="kw-hinweis kw-warn" data-kw-kein-serial hidden>
		Dein Browser kann nicht auf USB zugreifen. Bitte <strong>Chrome</strong> oder <strong>Edge</strong> am Computer verwenden.
	</div>

	<ol>
		<li>Panel per USB-Kabel mit dem Computer verbinden.</li>
		<li>Auf <em>Installieren</em> klicken und den Anschluss wählen (meist „CP210x“ oder „USB Serial“).</li>
		<li>Nach dem Flashen den Dialog schließen und unten im <em>Konfigurator</em> weitermachen.</li>
	</ol>

	<esp-web-install-button manifest="<?= kw_basis() ?>firmware/manifest.json">
		<button slot="activate" class="btn btn-primary"><i class="fas fa-download"></i> Installieren / Aktualisieren</button>
		<span slot="unsupported">Nur mit Chrome oder Edge am Computer möglich.</span>
		<span slot="not-allowed">Die Seite muss über https geöffnet werden.</span>
	</esp-web-install-button>

	<p class="kw-leise kw-klein">Bereits eingerichtete Panels aktualisieren sich automatisch, wenn „Updates automatisch“ im Konfigurator an ist.</p>
</div>
