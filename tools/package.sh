#!/usr/bin/env bash
# Baut den Upload-Ordner dist/WT32 (= SUBPAGES/link/WT32 auf devsven.de):
# Loader-Seite + Firmware (komplett für den Web-Installer, App-Teil für OTA) + Manifest.
set -euo pipefail
VER="${1:?Version fehlt}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/firmware/.pio/build/wt32-sc01"
PIO="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}"
OUT="$ROOT/dist/WT32"
rm -rf "$ROOT/dist" && mkdir -p "$OUT/firmware"
cp -r "$ROOT/loader/." "$OUT/"

BOOT_APP0="$PIO/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"
ESPTOOL="$PIO/packages/tool-esptoolpy/esptool.py"
python3 "$ESPTOOL" --chip esp32 merge_bin -o "$OUT/firmware/kirawt32-full.bin" \
  --flash_mode dio --flash_freq 80m --flash_size 4MB \
  0x1000 "$BUILD/bootloader.bin" \
  0x8000 "$BUILD/partitions.bin" \
  0xe000 "$BOOT_APP0" \
  0x10000 "$BUILD/firmware.bin"
cp "$BUILD/firmware.bin" "$OUT/firmware/kirawt32-ota.bin"

# Manifest für ESP Web Tools (Feld "ota" nutzt die Firmware für Updates).
# Endung .manifest, weil die .htaccess der Unterseiten .json-Dateien sperrt.
cat > "$OUT/firmware/kirawt32.manifest" <<JSON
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
echo "$VER" > "$OUT/firmware/version.txt"
(cd "$ROOT/dist" && zip -qr WT32-Loader.zip WT32)
echo "Fertig: $OUT (Version $VER)"
ls -la "$OUT/firmware"
