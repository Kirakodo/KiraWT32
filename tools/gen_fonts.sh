#!/usr/bin/env bash
# Erzeugt die LVGL-Schriften (Montserrat mit Umlauten + FontAwesome-Icons).
# Aufruf: tools/gen_fonts.sh <node_modules-Ordner mit lv_font_conv, @fontsource/montserrat, @fortawesome/fontawesome-free>
set -euo pipefail
NM="${1:?node_modules-Pfad fehlt}"
OUT="$(cd "$(dirname "$0")/.." && pwd)/firmware/src/fonts"
TXT="$NM/@fontsource/montserrat/files/montserrat-latin-500-normal.woff"
TXTB="$NM/@fontsource/montserrat/files/montserrat-latin-700-normal.woff"
FA="$NM/@fortawesome/fontawesome-free/webfonts/fa-solid-900.ttf"
RANGE="0x20-0x7E,0xA0-0xFF,0x2013,0x2022,0x2026,0x20AC"
ICONS="0xF0EB,0xF011,0xF205,0xF204,0xF2C9,0xF043,0xF185,0xF186,0xF0C2,0xF73D,0xF6C4,0xF2DC,0xF0E7,0xF75F,0xF72E,0xF740,0xF6C3,0xF015,0xF06D,0xF077,0xF078,0xF053,0xF054,0xF04D,0xF04B,0xF04C,0xF051,0xF048,0xF028,0xF023,0xF3C1,0xF3ED,0xF030,0xF03D,0xE2CA,0xF067,0xF068,0xF00D,0xF00C,0xF013,0xF1EB,0xF071,0xF0F3,0xF55A,0xF863,0xF1E6,0xF0C9,0xF05A,0xF53F,0xF7E4"
CONV="$NM/.bin/lv_font_conv"
gen() { # name size textfont iconsize
  "$CONV" --no-compress --bpp 4 --size "$2" --format lvgl --lv-include lvgl.h \
    --font "$3" -r "$RANGE" --font "$FA" -r "$ICONS" -o "$OUT/$1.c"
}
gen kw_font_14 14 "$TXT"
gen kw_font_20 20 "$TXT"
gen kw_font_28 28 "$TXTB"
"$CONV" --no-compress --bpp 4 --size 64 --format lvgl --lv-include lvgl.h \
  --font "$TXTB" -r "0x20,0x2D,0x2E,0x30-0x3A,0xB0,0x43" -o "$OUT/kw_font_64.c"
echo "Schriften erzeugt in $OUT"
