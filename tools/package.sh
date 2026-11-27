#!/usr/bin/env bash
# Baut drei Ordner:
#   dist/release/  -> Dateien für das GitHub Release (Firmware-Teile, Gesamtdatei, OTA-Datei, manifest.json)
#   dist/pages/    -> GitHub Pages: Skript, Stil, Installer (esptool-js); Firmware kommt aus dem neuesten Release
#   dist/keylink/  -> devsven.de SUBPAGES/keylink/WT32/ (nur PHP-Karten)
set -euo pipefail
VER="${1:?Version fehlt}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PIO="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}"
rm -rf "$ROOT/dist" && mkdir -p "$ROOT/dist"
cp -r "$ROOT/pages" "$ROOT/dist/pages"
cp -r "$ROOT/keylink" "$ROOT/dist/keylink"
OUT="$ROOT/dist/release"
mkdir -p "$OUT"

cp "$PIO/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin" "$OUT/boot_app0.bin"

# Varianten: 4 MB (Dateinamen ohne Zusatz, wie bisher) und 16 MB (Zusatz -16mb)
paket() {  # $1 = PlatformIO-Umgebung, $2 = Zusatz im Dateinamen, $3 = Flash-Größe
  local B="$ROOT/firmware/.pio/build/$1" Z="$2"
  cp "$B/bootloader.bin" "$OUT/bootloader$Z.bin"
  cp "$B/partitions.bin" "$OUT/partitions$Z.bin"
  local APP="kirawt32${Z}-ota.bin"
  cp "$B/firmware.bin" "$OUT/$APP"
  python3 "$PIO/packages/tool-esptoolpy/esptool.py" --chip esp32 merge_bin -o "$OUT/kirawt32${Z}-full.bin" \
    --flash_mode dio --flash_freq 80m --flash_size "$3" \
    0x1000 "$OUT/bootloader$Z.bin" 0x8000 "$OUT/partitions$Z.bin" 0xe000 "$OUT/boot_app0.bin" 0x10000 "$OUT/$APP"
}
paket wt32-sc01 "" 4MB
paket wt32-sc01-16mb "-16mb" 16MB

teile() {  # JSON-Liste der Teile einer Variante
  echo "[ { \"datei\": \"bootloader$1.bin\", \"adresse\": 4096 }, { \"datei\": \"partitions$1.bin\", \"adresse\": 32768 }, { \"datei\": \"boot_app0.bin\", \"adresse\": 57344 }, { \"datei\": \"kirawt32$1-ota.bin\", \"adresse\": 65536 } ]"
}

# Manifest für den Loader. Oben die 4-MB-Variante (für ältere Loader), unter "varianten" alle.
cat > "$OUT/manifest.json" <<JSON
{
  "name": "KiraWT32",
  "version": "$VER",
  "chip": "ESP32",
  "ota": "kirawt32-ota.bin",
  "teile": $(teile ""),
  "komplett": { "datei": "kirawt32-full.bin", "adresse": 0 },
  "varianten": [
    { "id": "4mb", "name": "4 MB Flash", "flash_mb": 4, "teile": $(teile ""), "komplett": { "datei": "kirawt32-full.bin", "adresse": 0 } },
    { "id": "16mb", "name": "16 MB Flash", "flash_mb": 16, "teile": $(teile "-16mb"), "komplett": { "datei": "kirawt32-16mb-full.bin", "adresse": 0 } }
  ]
}
JSON
python3 -m json.tool "$OUT/manifest.json" >/dev/null
touch "$ROOT/dist/pages/.nojekyll"
echo "Fertig (Version $VER)"
find "$ROOT/dist" -maxdepth 2 | sort
