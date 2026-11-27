#!/usr/bin/env bash
# Baut den Upload-Ordner dist/devsven.de – Ordner wie auf dem Server (Webroot htdocs):
#   SUBPAGES/keylink/WT32/  KeyLink-Bereiche (Loader.php, Konfigurator.php, Layout.php)
#   firmware/WT32/          öffentlich: Firmware, Manifest, Installer-Skripte
set -euo pipefail
VER="${1:?Version fehlt}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/firmware/.pio/build/wt32-sc01"
PIO="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}"
UP="$ROOT/dist/devsven.de"
OUT="$UP/firmware/WT32"
rm -rf "$ROOT/dist" && mkdir -p "$UP/SUBPAGES/keylink" "$UP/firmware"
cp -r "$ROOT/web/keylink/WT32" "$UP/SUBPAGES/keylink/"
cp -r "$ROOT/web/firmware/WT32" "$UP/firmware/"

BOOT_APP0="$PIO/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"
ESPTOOL="$PIO/packages/tool-esptoolpy/esptool.py"
python3 "$ESPTOOL" --chip esp32 merge_bin -o "$OUT/kirawt32-full.bin" \
  --flash_mode dio --flash_freq 80m --flash_size 4MB \
  0x1000 "$BUILD/bootloader.bin" \
  0x8000 "$BUILD/partitions.bin" \
  0xe000 "$BOOT_APP0" \
  0x10000 "$BUILD/firmware.bin"
cp "$BUILD/firmware.bin" "$OUT/kirawt32-ota.bin"

# Manifest für ESP Web Tools (Feld "ota" nutzt die Firmware für automatische Updates)
cat > "$OUT/manifest.json" <<JSON
{
  "name": "KiraWT32",
  "version": "$VER",
  "new_install_prompt_erase": true,
  "ota": "kirawt32-ota.bin",
  "builds": [
    { "chipFamily": "ESP32", "parts": [ { "path": "kirawt32-full.bin", "offset": 0 } ] }
  ]
}
JSON
echo "$VER" > "$OUT/version.txt"
(cd "$ROOT/dist" && zip -qr WT32-Upload.zip devsven.de)
echo "Fertig: $UP (Version $VER)"
find "$UP" -maxdepth 3 | sort
