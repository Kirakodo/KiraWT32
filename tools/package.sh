#!/usr/bin/env bash
# Baut drei Ordner:
#   dist/release/  -> Dateien für das GitHub Release (Firmware-Teile, Gesamtdatei, OTA-Datei, manifest.json)
#   dist/pages/    -> GitHub Pages: Skript, Stil, Installer (esptool-js); Firmware kommt aus dem neuesten Release
#   dist/keylink/  -> devsven.de SUBPAGES/keylink/WT32/ (nur PHP-Karten)
set -euo pipefail
VER="${1:?Version fehlt}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/firmware/.pio/build/wt32-sc01"
PIO="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}"
rm -rf "$ROOT/dist" && mkdir -p "$ROOT/dist"
cp -r "$ROOT/pages" "$ROOT/dist/pages"
cp -r "$ROOT/keylink" "$ROOT/dist/keylink"
OUT="$ROOT/dist/release"
mkdir -p "$OUT"

cp "$BUILD/bootloader.bin" "$OUT/bootloader.bin"
cp "$BUILD/partitions.bin" "$OUT/partitions.bin"
cp "$PIO/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin" "$OUT/boot_app0.bin"
cp "$BUILD/firmware.bin" "$OUT/kirawt32-ota.bin"
python3 "$PIO/packages/tool-esptoolpy/esptool.py" --chip esp32 merge_bin -o "$OUT/kirawt32-full.bin" \
  --flash_mode dio --flash_freq 80m --flash_size 4MB \
  0x1000 "$OUT/bootloader.bin" 0x8000 "$OUT/partitions.bin" 0xe000 "$OUT/boot_app0.bin" 0x10000 "$OUT/kirawt32-ota.bin"

# Manifest für den Loader: Teile mit Adresse (Einstellungen im NVS bleiben beim Aktualisieren erhalten)
cat > "$OUT/manifest.json" <<JSON
{
  "name": "KiraWT32",
  "version": "$VER",
  "chip": "ESP32",
  "ota": "kirawt32-ota.bin",
  "teile": [
    { "datei": "bootloader.bin", "adresse": 4096 },
    { "datei": "partitions.bin", "adresse": 32768 },
    { "datei": "boot_app0.bin", "adresse": 57344 },
    { "datei": "kirawt32-ota.bin", "adresse": 65536 }
  ],
  "komplett": { "datei": "kirawt32-full.bin", "adresse": 0 }
}
JSON
touch "$ROOT/dist/pages/.nojekyll"
echo "Fertig (Version $VER)"
find "$ROOT/dist" -maxdepth 2 | sort
