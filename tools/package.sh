#!/usr/bin/env bash
# Baut zwei Ordner:
#   dist/pages/    -> GitHub Pages (https://kirakodo.github.io/KiraWT32/): Firmware, Manifest, Installer, Skript, Stil
#   dist/keylink/  -> devsven.de SUBPAGES/keylink/WT32/ (nur PHP-Karten)
set -euo pipefail
VER="${1:?Version fehlt}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/firmware/.pio/build/wt32-sc01"
PIO="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}"
rm -rf "$ROOT/dist" && mkdir -p "$ROOT/dist"
cp -r "$ROOT/pages" "$ROOT/dist/pages"
cp -r "$ROOT/keylink" "$ROOT/dist/keylink"
OUT="$ROOT/dist/pages/firmware"
mkdir -p "$OUT"

BOOT_APP0="$PIO/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"
ESPTOOL="$PIO/packages/tool-esptoolpy/esptool.py"
python3 "$ESPTOOL" --chip esp32 merge_bin -o "$OUT/kirawt32-full.bin" \
  --flash_mode dio --flash_freq 80m --flash_size 4MB \
  0x1000 "$BUILD/bootloader.bin" \
  0x8000 "$BUILD/partitions.bin" \
  0xe000 "$BOOT_APP0" \
  0x10000 "$BUILD/firmware.bin"
cp "$BUILD/firmware.bin" "$OUT/kirawt32-ota.bin"

# Manifest für ESP Web Tools; Feld "ota" nutzt die Firmware für automatische Updates.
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
touch "$ROOT/dist/pages/.nojekyll"
echo "Fertig (Version $VER)"
find "$ROOT/dist" -maxdepth 2 | sort
