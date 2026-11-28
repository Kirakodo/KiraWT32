// Designer-Elemente (Standard-Betrieb ohne HA): frei platzierte Elemente aus /layout.json.
// Typen: d_text, d_taste, d_schalter, d_regler, d_wert, d_balken, d_flaeche, d_bild, d_uhr, d_seite
// Aktionen: keine | gpio | mqtt | http | seite | befehl     Quellen: mqtt | gpio
#include "kw.h"
#include <time.h>

struct DTile {
  String typ;
  JsonDocument def;
  lv_obj_t *obj = nullptr, *lbl = nullptr, *icon = nullptr, *slider = nullptr, *bar = nullptr;
  bool on = false;
  int vmin = 0, vmax = 100;
  lv_color_t farbe, farbeAn;
  bool hatFarbe = false;
  uint16_t *pix = nullptr;
  lv_image_dsc_t dsc{};
  uint32_t lastSend = 0;
};
static std::vector<DTile *> dts;

// ---------- Hilfen ----------
static bool parseColor(JsonVariantConst v, lv_color_t &out) {
  const char *s = v | "";
  if (s[0] != '#' || strlen(s) < 7) return false;
  out = lv_color_hex(strtoul(s + 1, nullptr, 16));
  return true;
}
static lv_color_t colorOr(JsonVariantConst v, lv_color_t def) {
  lv_color_t c;
  return parseColor(v, c) ? c : def;
}
static const lv_font_t *fontOf(int size) {
  return size >= 48 ? &kw_font_64 : size >= 26 ? &kw_font_28 : size >= 18 ? &kw_font_20 : &kw_font_14;
}
static const char *iconOf(const String &n) {
  static const struct { const char *n, *i; } M[] = {
      {"licht", ICO_LIGHT},   {"power", ICO_POWER},   {"temperatur", ICO_TEMP}, {"wasser", ICO_DROP},
      {"sonne", ICO_SUN},     {"mond", ICO_MOON},     {"wolke", ICO_CLOUD},     {"regen", ICO_RAIN},
      {"schnee", ICO_SNOW},   {"blitz", ICO_BOLT},    {"wind", ICO_WIND},       {"haus", ICO_HOME},
      {"feuer", ICO_FIRE},    {"hoch", ICO_UP},       {"runter", ICO_DOWN},     {"links", ICO_LEFT},
      {"rechts", ICO_RIGHT},  {"stopp", ICO_STOP},    {"play", ICO_PLAY},       {"pause", ICO_PAUSE},
      {"weiter", ICO_NEXT},   {"zurueck", ICO_PREV},  {"lautstaerke", ICO_VOLUME}, {"schloss", ICO_LOCK},
      {"offen", ICO_UNLOCK},  {"schild", ICO_SHIELD}, {"kamera", ICO_CAMERA},   {"plus", ICO_PLUS},
      {"minus", ICO_MINUS},   {"ok", ICO_OK},         {"x", ICO_CLOSE},         {"zahnrad", ICO_GEAR},
      {"wlan", ICO_WIFI},     {"warnung", ICO_WARN},  {"glocke", ICO_BELL},     {"luefter", ICO_FAN},
      {"stecker", ICO_PLUG},  {"menue", ICO_BARS},    {"info", ICO_INFO},       {"szene", ICO_SCENE},
  };
  for (auto &m : M)
    if (n == m.n) return m.i;
  return nullptr;
}
static bool truthy(const String &v) {
  String s = v;
  s.trim();
  s.toLowerCase();
  if (s == "on" || s == "an" || s == "true" || s == "ein" || s == "open" || s == "offen") return true;
  if (s == "off" || s == "aus" || s == "false" || s == "closed" || s == "zu" || s == "") return false;
  return s.toFloat() != 0;
}
static String fill(String s, const String &wert) {
  s.replace("{wert}", wert);
  s.replace("{panel}", cfg.panel);
  return s;
}

// ---------- Aktion ausführen ----------
// wert: "an"/"aus" (Schalter), Zahl (Regler) oder "" (Taste)
static void runAction(DTile *t, const String &wert) {
  JsonObjectConst a = t->def["aktion"];
  String typ = a["typ"] | "keine";
  bool schalter = t->typ == "d_schalter";
  if (typ == "gpio") {
    int pin = a["pin"] | -1;
    String w = a["wert"] | "umschalten";
    int v;
    if (t->typ == "d_regler") v = wert.toInt();
    else if (schalter) v = wert == "an" ? 1 : 0;
    else if (w == "an") v = 1;
    else if (w == "aus") v = 0;
    else if (w == "umschalten") v = gpio_get(pin) > 0 ? 0 : 1;
    else v = w.toInt();
    if (!gpio_set(pin, v)) ui_popup("GPIO", "Pin " + String(pin) + " ist nicht als Ausgang/PWM eingerichtet (Konfigurator \xE2\x86\x92 Anschl\xC3\xBCsse).", 4);
  } else if (typ == "mqtt") {
    String topic = fill(a["topic"] | "", wert);
    String p;
    if (schalter) p = wert == "an" ? (a["payload_an"] | "ON") : (a["payload_aus"] | "OFF");
    else p = a["payload"] | (wert.length() ? "{wert}" : "1");
    if (topic.length() && !mqtt_pub(topic, fill(p, wert), a["retain"] | false))
      ui_popup("MQTT", "Nicht verbunden \xE2\x80\x93 Broker im Konfigurator pr\xC3\xBC" "fen.", 4);
  } else if (typ == "http") {
    String url = a["url"] | "";
    if (schalter && wert == "an" && a["url_an"].is<const char *>()) url = a["url_an"] | "";
    if (schalter && wert == "aus" && a["url_aus"].is<const char *>()) url = a["url_aus"] | "";
    if (!url.length()) return;
    if (!kw_http(a["methode"] | "GET", fill(url, wert), fill(a["body"] | "", wert)))
      ui_popup("HTTP", "Aufruf fehlgeschlagen:\n" + url, 4);
  } else if (typ == "seite") {
    layout_set_page(a["ziel"] | 0);
  } else if (typ == "befehl") {  // z. B. {"aktion":"helligkeit","wert":50}
    JsonDocument d;
    if (a["befehl"].is<JsonObjectConst>()) d.set(a["befehl"]);
    else deserializeJson(d, fill(a["befehl"] | "{}", wert));
    if (wert.length() && !d["wert"].is<int>()) d["wert"] = wert.toInt();
    kw_command(d.as<JsonObjectConst>());
  }
}

// ---------- Anzeige aktualisieren ----------
static void setOn(DTile *t, bool on) {
  t->on = on;
  if (!t->obj) return;
  if (t->typ == "d_schalter") {
    lv_obj_set_style_bg_color(t->obj, on ? t->farbeAn : t->farbe, 0);
    if (t->hatFarbe || on) lv_obj_set_style_bg_opa(t->obj, LV_OPA_COVER, 0);
    if (t->icon) lv_obj_set_style_text_color(t->icon, on ? lv_color_white() : colorOr(t->def["textfarbe"], th.textDim), 0);
  }
}
static void showValue(DTile *t, const String &raw) {
  if (t->typ == "d_schalter") { setOn(t, truthy(raw)); return; }
  float f = raw.toFloat();
  if (t->slider && !lv_obj_has_state(t->slider, LV_STATE_PRESSED) && millis() - t->lastSend > 1500)
    lv_slider_set_value(t->slider, (int)f, LV_ANIM_OFF);
  if (t->bar) lv_bar_set_value(t->bar, (int)f, LV_ANIM_ON);
  if (t->lbl && (t->typ == "d_wert" || t->typ == "d_text" || t->typ == "d_balken")) {
    String s = raw;
    int dec = t->def["dezimal"] | -1;
    if (dec >= 0 && (isdigit(raw[0]) || raw[0] == '-')) s = String(f, dec);
    String fmt = t->def["format"] | "";
    if (!fmt.length()) fmt = t->typ == "d_text" ? String(t->def["text"] | "{wert}") : "{wert}" + String(t->def["einheit"] | "");
    if (fmt.indexOf("{wert}") < 0) fmt += " {wert}";
    fmt.replace("{wert}", s);
    lv_label_set_text(t->lbl, fmt.c_str());
  }
}
static String jsonKey(const String &payload, const String &key) {
  if (!key.length()) return payload;
  JsonDocument d;
  if (deserializeJson(d, payload)) return payload;
  JsonVariantConst v = d.as<JsonVariantConst>();
  int s = 0;
  while (s <= (int)key.length()) {  // Pfad mit Punkten: a.b.c
    int e = key.indexOf('.', s);
    if (e < 0) e = key.length();
    v = v[key.substring(s, e)];
    s = e + 1;
  }
  if (v.isNull()) return "";
  if (v.is<const char *>()) return v.as<const char *>();
  String o;
  serializeJson(v, o);
  return o;
}
static void bindSource(DTile *t) {
  JsonObjectConst q = t->def["quelle"];
  String typ = q["typ"] | "";
  JsonObjectConst a = t->def["aktion"];
  if (!typ.length() && (a["typ"] | "") == String("gpio") && t->typ != "d_taste") {  // Schalter/Regler auf GPIO: Zustand vom Pin
    int pin = a["pin"] | -1;
    gpio_watch(pin, [t](int v) { showValue(t, String(v)); });
    return;
  }
  if (typ == "gpio") {
    gpio_watch(q["pin"] | -1, [t](int v) { showValue(t, String(v)); });
  } else if (typ == "mqtt") {
    String topic = q["topic"] | "";
    String key = q["schluessel"] | "";
    if (topic.length()) mqtt_sub(topic, [t, key](const String &, const String &p) { showValue(t, jsonKey(p, key)); });
  }
}

// ---------- Ereignisse ----------
static void onClick(lv_event_t *e) {
  DTile *t = (DTile *)lv_event_get_user_data(e);
  if (t->typ == "d_schalter") {
    bool n = !t->on;
    JsonObjectConst q = t->def["quelle"];
    bool hasSrc = q["typ"].is<const char *>() || (t->def["aktion"]["typ"] | "") == String("gpio");
    if (!hasSrc || (q["typ"] | "") == String("mqtt")) setOn(t, n);  // sofort zeigen, Rückmeldung korrigiert
    runAction(t, n ? "an" : "aus");
  } else {
    runAction(t, "");
  }
}
static void onSlider(lv_event_t *e) {
  DTile *t = (DTile *)lv_event_get_user_data(e);
  int v = lv_slider_get_value(t->slider);
  if (t->lbl) lv_label_set_text_fmt(t->lbl, "%s %d%s", (const char *)(t->def["text"] | ""), v, (const char *)(t->def["einheit"] | ""));
  t->lastSend = millis();
  runAction(t, String(v));
}

// ---------- Aufbau ----------
static lv_obj_t *mkBase(DTile *t, const TileCtx &c, bool clickable) {
  lv_obj_t *o = lv_obj_create(c.parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_size(o, c.w, c.h);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  t->hatFarbe = parseColor(c.def["farbe"], t->farbe);
  if (!t->hatFarbe) t->farbe = th.card;
  t->farbeAn = colorOr(c.def["farbe_an"], th.accent);
  lv_obj_set_style_bg_color(o, t->farbe, 0);
  lv_obj_set_style_bg_opa(o, t->hatFarbe ? (lv_opa_t)(c.def["deckkraft"] | 255) : LV_OPA_TRANSP, 0);
  lv_obj_set_style_radius(o, c.def["radius"] | 0, 0);
  int rahmen = c.def["rahmen"] | 0;
  if (rahmen > 0) {
    lv_obj_set_style_border_width(o, rahmen, 0);
    lv_obj_set_style_border_color(o, colorOr(c.def["rahmenfarbe"], th.textDim), 0);
  }
  lv_obj_set_style_clip_corner(o, true, 0);
  if (clickable) {
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_transform_scale(o, 245, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(o, t->hatFarbe ? lv_color_lighten(t->farbe, 40) : th.cardOn, LV_STATE_PRESSED);
    lv_obj_add_event_cb(o, onClick, LV_EVENT_CLICKED, t);
  }
  t->obj = o;
  return o;
}
static lv_obj_t *mkText(DTile *t, lv_obj_t *p, const TileCtx &c, const char *txt, int defSize) {
  lv_obj_t *l = lv_label_create(p);
  lv_obj_set_style_text_font(l, fontOf(c.def["schrift"] | defSize), 0);
  lv_obj_set_style_text_color(l, colorOr(c.def["textfarbe"], th.text), 0);
  String al = c.def["ausrichtung"] | "mitte";
  lv_obj_set_style_text_align(l, al == "links" ? LV_TEXT_ALIGN_LEFT : al == "rechts" ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_width(l, c.w - 8);
  lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  lv_label_set_text(l, txt);
  lv_obj_align(l, al == "links" ? LV_ALIGN_LEFT_MID : al == "rechts" ? LV_ALIGN_RIGHT_MID : LV_ALIGN_CENTER, al == "links" ? 4 : al == "rechts" ? -4 : 0, 0);
  return l;
}
// Icon (oben/links) + Text
static void iconAndText(DTile *t, const TileCtx &c, int defSize) {
  const char *ic = iconOf(c.def["icon"] | "");
  String txt = c.def["text"] | "";
  if (ic && txt.length() && c.h >= 70) {
    t->icon = lv_label_create(t->obj);
    lv_obj_set_style_text_font(t->icon, c.h >= 110 ? &kw_font_64 : &kw_font_28, 0);
    lv_obj_set_style_text_color(t->icon, colorOr(c.def["textfarbe"], th.text), 0);
    lv_label_set_text(t->icon, ic);
    lv_obj_align(t->icon, LV_ALIGN_CENTER, 0, -c.h / 6);
    t->lbl = mkText(t, t->obj, c, txt.c_str(), 14);
    lv_obj_align(t->lbl, LV_ALIGN_BOTTOM_MID, 0, -6);
    lv_obj_set_height(t->lbl, LV_SIZE_CONTENT);
  } else if (ic && txt.length()) {
    String s = String(ic) + "  " + txt;
    t->lbl = mkText(t, t->obj, c, s.c_str(), defSize);
    t->icon = t->lbl;
  } else if (ic) {
    t->icon = mkText(t, t->obj, c, ic, c.h >= 110 ? 64 : 28);
  } else {
    t->lbl = mkText(t, t->obj, c, txt.c_str(), defSize);
  }
}

static void loadImage(DTile *t, const TileCtx &c) {
  String f = c.def["datei"] | "";
  if (!f.length()) return;
  uint8_t *buf = nullptr;
  size_t len = 0;
  if (!fs_read_bin(f, &buf, &len)) {
    mkText(t, t->obj, c, ICO_CAMERA "\nBild fehlt", 14);
    return;
  }
  t->pix = (uint16_t *)heap_caps_malloc(c.w * c.h * 2, MALLOC_CAP_SPIRAM);
  bool ok = t->pix && board_jpg_to_rgb565(buf, len, t->pix, c.w, c.h);
  heap_caps_free(buf);
  if (!ok) {
    mkText(t, t->obj, c, ICO_WARN "\nBild ung\xC3\xBCltig", 14);
    return;
  }
  t->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
  t->dsc.header.cf = LV_COLOR_FORMAT_RGB565;
  t->dsc.header.w = c.w;
  t->dsc.header.h = c.h;
  t->dsc.header.stride = c.w * 2;
  t->dsc.data_size = c.w * c.h * 2;
  t->dsc.data = (const uint8_t *)t->pix;
  lv_obj_t *img = lv_image_create(t->obj);
  lv_image_set_src(img, &t->dsc);
  lv_obj_center(img);
  lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
}

static void clockUpdate(DTile *t) {
  struct tm tm;
  if (!t->lbl || !time_ok() || !getLocalTime(&tm, 0)) return;
  static const char *WT[] = {"Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"};
  String fmt = t->def["format"] | "uhr";
  char b[64];
  if (fmt == "datum") snprintf(b, sizeof b, "%s, %02d.%02d.%04d", WT[tm.tm_wday], tm.tm_mday, tm.tm_mon + 1, tm.tm_year + 1900);
  else if (fmt == "sekunden") snprintf(b, sizeof b, "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
  else if (fmt == "beides") snprintf(b, sizeof b, "%02d:%02d\n%s, %02d.%02d.", tm.tm_hour, tm.tm_min, WT[tm.tm_wday], tm.tm_mday, tm.tm_mon + 1);
  else snprintf(b, sizeof b, "%02d:%02d", tm.tm_hour, tm.tm_min);
  if (strcmp(lv_label_get_text(t->lbl), b)) lv_label_set_text(t->lbl, b);
}

lv_obj_t *dtile_create(const TileCtx &c) {
  DTile *t = new DTile();
  t->typ = c.def["typ"] | "";
  t->def.set(c.def);
  dts.push_back(t);
  const String &ty = t->typ;
  if (ty == "d_seite" && !t->def["aktion"].is<JsonObject>()) {  // Seitenwechsel-Taste
    t->def["aktion"]["typ"] = "seite";
    t->def["aktion"]["ziel"] = c.def["ziel"] | 0;
  }
  if (ty == "d_taste" || ty == "d_seite" || ty == "d_schalter") {
    mkBase(t, c, true);
    if (!t->hatFarbe) {
      lv_obj_set_style_bg_opa(t->obj, LV_OPA_COVER, 0);
      lv_obj_set_style_radius(t->obj, c.def["radius"] | 12, 0);
    }
    iconAndText(t, c, 20);
    if (ty == "d_schalter") setOn(t, false);
  } else if (ty == "d_regler") {
    mkBase(t, c, false);
    bool vert = c.h > c.w;
    t->vmin = c.def["min"] | 0;
    t->vmax = c.def["max"] | 100;
    t->slider = lv_slider_create(t->obj);
    lv_slider_set_range(t->slider, t->vmin, t->vmax);
    String txt = c.def["text"] | "";
    int top = txt.length() && !vert ? 22 : 0;
    if (vert) lv_obj_set_size(t->slider, min(28, c.w - 16), c.h - 24);
    else lv_obj_set_size(t->slider, c.w - 28, min(24, c.h - top - 12));
    lv_obj_align(t->slider, LV_ALIGN_CENTER, 0, top / 2);
    lv_obj_set_style_bg_color(t->slider, t->farbeAn, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(t->slider, t->farbeAn, LV_PART_KNOB);
    lv_obj_add_event_cb(t->slider, onSlider, LV_EVENT_RELEASED, t);
    lv_obj_add_event_cb(t->slider, [](lv_event_t *e) {
      DTile *t = (DTile *)lv_event_get_user_data(e);
      if (t->lbl) lv_label_set_text_fmt(t->lbl, "%s %d%s", (const char *)(t->def["text"] | ""), (int)lv_slider_get_value(t->slider), (const char *)(t->def["einheit"] | ""));
    }, LV_EVENT_VALUE_CHANGED, t);
    if (top) {
      t->lbl = mkText(t, t->obj, c, txt.c_str(), 14);
      lv_obj_align(t->lbl, LV_ALIGN_TOP_MID, 0, 2);
      lv_obj_set_height(t->lbl, LV_SIZE_CONTENT);
    }
  } else if (ty == "d_wert") {
    mkBase(t, c, false);
    String titel = c.def["titel"] | "";
    t->lbl = mkText(t, t->obj, c, "\xE2\x80\x93", 28);
    if (titel.length()) {
      lv_obj_t *tl = lv_label_create(t->obj);
      lv_obj_set_style_text_font(tl, &kw_font_14, 0);
      lv_obj_set_style_text_color(tl, colorOr(c.def["titelfarbe"], th.textDim), 0);
      lv_label_set_text(tl, titel.c_str());
      lv_obj_align(tl, LV_ALIGN_TOP_MID, 0, 4);
      lv_obj_align(t->lbl, LV_ALIGN_CENTER, 0, 8);
    }
  } else if (ty == "d_balken") {
    mkBase(t, c, false);
    t->vmin = c.def["min"] | 0;
    t->vmax = c.def["max"] | 100;
    bool vert = c.h > c.w;
    t->bar = lv_bar_create(t->obj);
    lv_bar_set_range(t->bar, t->vmin, t->vmax);
    lv_obj_set_style_bg_color(t->bar, t->farbeAn, LV_PART_INDICATOR);
    if (vert) {
      lv_obj_set_size(t->bar, c.w - 8, c.h - 26);
      lv_obj_align(t->bar, LV_ALIGN_TOP_MID, 0, 4);
    } else {
      lv_obj_set_size(t->bar, c.w - 8, max(8, c.h - 26));
      lv_obj_align(t->bar, LV_ALIGN_BOTTOM_MID, 0, -4);
    }
    t->lbl = mkText(t, t->obj, c, "\xE2\x80\x93", 14);
    lv_obj_set_height(t->lbl, LV_SIZE_CONTENT);
    lv_obj_align(t->lbl, vert ? LV_ALIGN_BOTTOM_MID : LV_ALIGN_TOP_MID, 0, vert ? -2 : 2);
  } else if (ty == "d_bild") {
    mkBase(t, c, t->def["aktion"]["typ"].is<const char *>());
    loadImage(t, c);
  } else if (ty == "d_uhr") {
    mkBase(t, c, false);
    t->lbl = mkText(t, t->obj, c, "--:--", 28);
    clockUpdate(t);
  } else if (ty == "d_flaeche") {
    mkBase(t, c, t->def["aktion"]["typ"].is<const char *>());
    if (!t->hatFarbe) {
      lv_obj_set_style_bg_color(t->obj, th.card, 0);
      lv_obj_set_style_bg_opa(t->obj, LV_OPA_COVER, 0);
    }
  } else {  // d_text und Unbekanntes
    mkBase(t, c, t->def["aktion"]["typ"].is<const char *>());
    String txt = c.def["text"] | "";
    if (ty != "d_text") txt = "Typ \"" + ty + "\"?";
    t->lbl = mkText(t, t->obj, c, txt.c_str(), 20);
  }
  // Text-Label über die ganze Höhe zentrieren (außer bei eigener Anordnung)
  bindSource(t);
  return t->obj;
}

void dtiles_reset() {
  for (DTile *t : dts) {
    if (t->pix) heap_caps_free(t->pix);
    delete t;
  }
  dts.clear();
}

void dtiles_loop() {
  static uint32_t last = 0;
  if (millis() - last < 1000) return;
  last = millis();
  for (DTile *t : dts)
    if (t->typ == "d_uhr") clockUpdate(t);
}
