// Designer-Elemente (Standard-Betrieb ohne HA): frei platzierte Elemente aus /layout.json.
// Typen: d_text, d_taste, d_schalter, d_regler, d_wert, d_balken, d_flaeche, d_bild, d_uhr, d_seite,
//        d_bogen (Rundanzeige), d_led (Statuslampe), d_diagramm (Verlauf), d_stepper (Plus/Minus), d_wetter (Open-Meteo)
// Aktionen: keine | gpio | mqtt | http | seite | befehl     Quellen: mqtt | gpio | http (Abfrage im Intervall)
// Platzhalter in Topics, Nachrichten, Adressen, Inhalten: {wert} {wert255} {wert254} {wert1} {an} {AN} {an01} {panel}
#include "kw.h"
#include <time.h>

struct DTile {
  String typ;
  JsonDocument def;
  lv_obj_t *obj = nullptr, *lbl = nullptr, *icon = nullptr, *slider = nullptr, *bar = nullptr;
  lv_obj_t *arc = nullptr, *chart = nullptr, *sub = nullptr, *dot = nullptr;
  lv_chart_series_t *ser = nullptr;
  bool on = false;
  int vmin = 0, vmax = 100;
  float wert = 0, schritt = 1;           // Stepper
  uint32_t sendeAm = 0;                  // Stepper: verzögert senden
  uint32_t pollAm = 0, intervall = 10000;
  bool pollLaeuft = false;
  lv_color_t farbe, farbeAn, farbeAus;
  bool hatFarbe = false;
  uint16_t *pix = nullptr;
  lv_image_dsc_t dsc{};
  uint32_t lastSend = 0;
  std::vector<float> verlauf;            // Diagramm
};
static std::vector<DTile *> dts;
static uint32_t dgen = 1;  // ändert sich bei jedem Neuaufbau (für verspätete HTTP-Antworten)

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
  if (s == "on" || s == "an" || s == "true" || s == "ein" || s == "open" || s == "offen" || s == "armed" || s == "scharf") return true;
  if (s == "off" || s == "aus" || s == "false" || s == "closed" || s == "zu" || s == "" || s == "null" || s == "disarmed") return false;
  return s.toFloat() != 0;
}
static String num(float f) {
  if (f == (int)f) return String((int)f);
  return String(f, 2);
}
static String fill(String s, const String &wert, bool an) {
  float f = wert.toFloat();
  s.replace("{wert255}", String((int)lroundf(constrain(f, 0, 100) * 2.55f)));
  s.replace("{wert254}", String(max(1, (int)lroundf(constrain(f, 0, 100) * 2.54f))));
  s.replace("{wert1}", String(constrain(f, 0, 100) / 100.0f, 2));
  s.replace("{wert}", wert);
  s.replace("{an01}", an ? "1" : "0");
  s.replace("{an}", an ? "true" : "false");
  s.replace("{AN}", an ? "ON" : "OFF");
  s.replace("{panel}", cfg.panel);
  return s;
}

static void pollNow(DTile *t, uint32_t inMs = 0) {
  if (String(t->def["quelle"]["typ"] | "") == "http" || t->typ == "d_wetter") t->pollAm = millis() + inMs;
}

// ---------- Aktion ausführen ----------
// wert: Zahl als Text (Regler/Stepper/Schalter 1/0) oder "" (Taste); an: Schalter-Zustand
static void runAction(DTile *t, const String &wert, bool an = true) {
  JsonObjectConst a = t->def["aktion"];
  String typ = a["typ"] | "keine";
  bool schalter = t->typ == "d_schalter";
  if (typ == "gpio") {
    int pin = a["pin"] | -1;
    String w = a["wert"] | "umschalten";
    int v;
    if (t->typ == "d_regler" || t->typ == "d_stepper") v = wert.toInt();
    else if (schalter) v = an ? 1 : 0;
    else if (w == "an") v = 1;
    else if (w == "aus") v = 0;
    else if (w == "umschalten") v = gpio_get(pin) > 0 ? 0 : 1;
    else v = w.toInt();
    if (!gpio_set(pin, v)) ui_popup("GPIO", "Pin " + String(pin) + " ist nicht als Ausgang/PWM eingerichtet (Konfigurator \xE2\x86\x92 Anschl\xC3\xBCsse).", 4);
  } else if (typ == "mqtt") {
    String topic = a["topic"] | "";
    if (schalter && !an && a["topic_aus"].is<const char *>()) topic = a["topic_aus"] | "";
    String p;
    if (schalter) p = an ? (a["payload_an"] | "ON") : (a["payload_aus"] | "OFF");
    else p = a["payload"] | (wert.length() ? "{wert}" : "1");
    topic = fill(topic, wert, an);
    if (topic.length() && !mqtt_pub(topic, fill(p, wert, an), a["retain"] | false))
      ui_popup("MQTT", "Nicht verbunden \xE2\x80\x93 Broker im Konfigurator pr\xC3\xBC" "fen.", 4);
  } else if (typ == "http") {
    String url = a["url"] | "", body = a["body"] | "";
    if (schalter && an && a["url_an"].is<const char *>()) url = a["url_an"] | "";
    if (schalter && !an && a["url_aus"].is<const char *>()) url = a["url_aus"] | "";
    if (schalter && an && a["body_an"].is<const char *>()) body = a["body_an"] | "";
    if (schalter && !an && a["body_aus"].is<const char *>()) body = a["body_aus"] | "";
    if (!url.length()) return;
    url = fill(url, wert, an);
    uint32_t g = dgen;
    bool ok = http_async(a["methode"] | "GET", url, fill(body, wert, an), [t, g, url](int code, const String &) {
      if (g != dgen) return;
      if (code <= 0 || code >= 400) ui_popup("Ger\xC3\xA4t", (code <= 0 ? String("Nicht erreichbar:\n") : "Fehler " + String(code) + ":\n") + url, 4);
      pollNow(t, 300);  // Zustand gleich neu abfragen
    }, a["kopf"] | "");
    if (!ok) ui_popup("Ger\xC3\xA4t", "Zu viele Anfragen gleichzeitig.", 3);
  } else if (typ == "seite") {
    layout_set_page(a["ziel"] | 0);
  } else if (typ == "befehl") {  // z. B. {"aktion":"helligkeit","wert":50}
    JsonDocument d;
    if (a["befehl"].is<JsonObjectConst>()) d.set(a["befehl"]);
    else deserializeJson(d, fill(a["befehl"] | "{}", wert, an));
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
  } else if (t->typ == "d_led" && t->dot) {
    lv_obj_set_style_bg_color(t->dot, on ? t->farbeAn : t->farbeAus, 0);
    lv_obj_set_style_shadow_width(t->dot, on ? 14 : 0, 0);
    lv_obj_set_style_shadow_color(t->dot, t->farbeAn, 0);
    if (t->lbl) {
      String txt = on ? String(t->def["text_an"] | (t->def["text"] | "")) : String(t->def["text_aus"] | (t->def["text"] | ""));
      lv_label_set_text(t->lbl, txt.c_str());
    }
  }
}
static String formatWert(DTile *t, const String &raw) {
  float f = raw.toFloat();
  String s = raw;
  int dec = t->def["dezimal"] | -1;
  bool isNum = raw.length() && (isdigit(raw[0]) || raw[0] == '-');
  if (dec >= 0 && isNum) s = String(f, dec);
  if (t->def["umrechnung"].is<float>() && isNum) s = String(f * (t->def["umrechnung"] | 1.0f), max(dec, 0));
  String fmt = t->def["format"] | "";
  if (!fmt.length()) fmt = t->typ == "d_text" ? String(t->def["text"] | "{wert}") : "{wert}" + String(t->def["einheit"] | "");
  if (fmt.indexOf("{wert}") < 0) fmt += " {wert}";
  fmt.replace("{wert}", s);
  return fmt;
}
static void stepperZeigen(DTile *t) {
  if (!t->lbl) return;
  String raw = (t->def["dezimal"] | -1) >= 0 ? String(t->wert, (int)(t->def["dezimal"] | 0)) : num(t->wert);
  String s = raw + String(t->def["einheit"] | "");
  lv_label_set_text(t->lbl, s.c_str());
}
static void showValue(DTile *t, const String &raw) {
  if (t->typ == "d_schalter" || t->typ == "d_led") { setOn(t, truthy(raw)); return; }
  float f = raw.toFloat();
  if (t->def["umrechnung"].is<float>()) f *= t->def["umrechnung"] | 1.0f;
  if (t->slider && !lv_obj_has_state(t->slider, LV_STATE_PRESSED) && millis() - t->lastSend > 1500)
    lv_slider_set_value(t->slider, (int)f, LV_ANIM_OFF);
  if (t->bar) lv_bar_set_value(t->bar, (int)f, LV_ANIM_ON);
  if (t->arc) lv_arc_set_value(t->arc, (int)constrain(f, t->vmin, t->vmax));
  if (t->typ == "d_stepper") {
    if (!t->sendeAm && millis() - t->lastSend > 1500) { t->wert = f; stepperZeigen(t); }
    return;
  }
  if (t->chart && t->ser) {
    t->verlauf.push_back(f);
    size_t n = t->def["punkte"] | 60;
    while (t->verlauf.size() > n) t->verlauf.erase(t->verlauf.begin());
    float lo = t->def["min"] | 0.0f, hi = t->def["max"] | 0.0f;
    if (hi <= lo) {  // automatisch
      lo = hi = t->verlauf[0];
      for (float v : t->verlauf) { lo = min(lo, v); hi = max(hi, v); }
      float pad = max(0.5f, (hi - lo) * 0.1f);
      lo -= pad; hi += pad;
    }
    lv_chart_set_range(t->chart, LV_CHART_AXIS_PRIMARY_Y, (int)floorf(lo * 10), (int)ceilf(hi * 10));
    lv_chart_set_all_value(t->chart, t->ser, LV_CHART_POINT_NONE);
    for (float v : t->verlauf) lv_chart_set_next_value(t->chart, t->ser, (int)lroundf(v * 10));
  }
  if (t->lbl && (t->typ == "d_wert" || t->typ == "d_text" || t->typ == "d_balken" || t->typ == "d_bogen" || t->typ == "d_diagramm"))
    lv_label_set_text(t->lbl, formatWert(t, raw).c_str());
}
// JSON-Pfad mit Punkten, Zahlen = Listenplatz: "lights.1.state.on", "switch:0.output", "AM2301.Temperature"
static String jsonKey1(const String &payload, const String &key);
static String jsonKey(const String &payload, const String &key) {  // "POWER1|POWER": erster Treffer
  if (key.indexOf('|') < 0) return jsonKey1(payload, key);
  int s = 0;
  while (s <= (int)key.length()) {
    int e = key.indexOf('|', s);
    if (e < 0) e = key.length();
    String r = jsonKey1(payload, key.substring(s, e));
    if (r.length()) return r;
    s = e + 1;
  }
  return "";
}
static String jsonKey1(const String &payload, const String &key) {
  if (!key.length()) return payload;
  JsonDocument d;
  if (deserializeJson(d, payload)) return payload;
  JsonVariantConst v = d.as<JsonVariantConst>();
  int s = 0;
  while (s <= (int)key.length() && !v.isNull()) {
    int e = key.indexOf('.', s);
    if (e < 0) e = key.length();
    String k = key.substring(s, e);
    bool zahl = k.length() && strspn(k.c_str(), "0123456789") == k.length();
    if (zahl && v.is<JsonArrayConst>()) v = v[k.toInt()];
    else v = v[k];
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
  if (!typ.length() && String(a["typ"] | "") == "gpio" && t->typ != "d_taste") {  // Schalter/Regler auf GPIO: Zustand vom Pin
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
  } else if (typ == "http") {
    t->intervall = max(2, (int)(q["intervall"] | 10)) * 1000UL;
    t->pollAm = millis() + 500 + dts.size() * 150;  // gestaffelt starten
  }
}

// ---------- Wetter (Open-Meteo, ohne Schlüssel) ----------
static const char *wmoIcon(int c, bool tag) {
  if (c == 0 || c == 1) return tag ? ICO_SUN : ICO_MOON;
  if (c == 2) return tag ? ICO_CLOUD_SUN : ICO_CLOUD_MOON;
  if (c == 3) return ICO_CLOUD;
  if (c == 45 || c == 48) return ICO_FOG;
  if (c >= 51 && c <= 67) return c >= 65 ? ICO_POUR : ICO_RAIN;
  if ((c >= 71 && c <= 77) || c == 85 || c == 86) return ICO_SNOW;
  if (c >= 80 && c <= 82) return ICO_POUR;
  if (c >= 95) return ICO_BOLT;
  return ICO_CLOUD;
}
static const char *wmoText(int c) {
  if (c == 0) return "Klar";
  if (c == 1) return "Überwiegend klar";
  if (c == 2) return "Teils bewölkt";
  if (c == 3) return "Bewölkt";
  if (c == 45 || c == 48) return "Nebel";
  if (c >= 51 && c <= 57) return "Nieselregen";
  if (c >= 61 && c <= 67) return "Regen";
  if (c >= 71 && c <= 77) return "Schnee";
  if (c >= 80 && c <= 82) return "Regenschauer";
  if (c == 85 || c == 86) return "Schneeschauer";
  if (c >= 95) return "Gewitter";
  return "–";
}
static String wetterUrl(DTile *t) {
  return "https://api.open-meteo.com/v1/forecast?latitude=" + String(t->def["breite"] | 52.52f, 3) + "&longitude=" + String(t->def["laenge"] | 13.405f, 3) +
         "&current=temperature_2m,weather_code,is_day,relative_humidity_2m,wind_speed_10m&daily=temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=1";
}
static void wetterZeigen(DTile *t, const String &body) {
  JsonDocument d;
  if (deserializeJson(d, body)) return;
  JsonObjectConst cu = d["current"];
  if (cu.isNull()) return;
  int code = cu["weather_code"] | 3;
  bool tag = (cu["is_day"] | 1) == 1;
  if (t->icon) lv_label_set_text(t->icon, wmoIcon(code, tag));
  if (t->lbl) lv_label_set_text_fmt(t->lbl, "%.0f\xC2\xB0", (double)(cu["temperature_2m"] | 0.0f));
  if (t->sub) {
    char b[96];
    snprintf(b, sizeof b, "%s\n%.0f\xC2\xB0 / %.0f\xC2\xB0  \xC2\xB7  %d %%", wmoText(code), (double)(d["daily"]["temperature_2m_max"][0] | 0.0f),
             (double)(d["daily"]["temperature_2m_min"][0] | 0.0f), (int)(cu["relative_humidity_2m"] | 0));
    lv_label_set_text(t->sub, b);
  }
}

// ---------- Ereignisse ----------
static void onClick(lv_event_t *e) {
  DTile *t = (DTile *)lv_event_get_user_data(e);
  if (t->typ == "d_schalter") {
    bool n = !t->on;
    JsonObjectConst q = t->def["quelle"];
    bool hasSrc = q["typ"].is<const char *>() || String(t->def["aktion"]["typ"] | "") == "gpio";
    String qt = q["typ"] | "";
    if (!hasSrc || qt == "mqtt" || qt == "http") setOn(t, n);  // sofort zeigen, Rückmeldung korrigiert
    runAction(t, n ? "1" : "0", n);
  } else if (t->typ == "d_wetter") {
    pollNow(t);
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
static void onStep(DTile *t, int dir) {
  t->wert = constrain(t->wert + dir * t->schritt, (float)t->vmin, (float)t->vmax);
  stepperZeigen(t);
  t->sendeAm = millis() + 700;  // erst senden, wenn nicht mehr getippt wird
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
  } else if (ty == "d_bogen") {  // Rundanzeige
    mkBase(t, c, false);
    t->vmin = c.def["min"] | 0;
    t->vmax = c.def["max"] | 100;
    if (t->vmax <= t->vmin) t->vmax = t->vmin + 1;
    String titel = c.def["titel"] | "";
    int d = min(c.w, c.h - (titel.length() ? 18 : 0)) - 6;
    t->arc = lv_arc_create(t->obj);
    lv_obj_set_size(t->arc, d, d);
    lv_arc_set_bg_angles(t->arc, 135, 45);
    lv_arc_set_range(t->arc, t->vmin, t->vmax);
    lv_arc_set_value(t->arc, t->vmin);
    lv_obj_remove_style(t->arc, nullptr, LV_PART_KNOB);
    lv_obj_remove_flag(t->arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(t->arc, max(6, d / 9), LV_PART_MAIN);
    lv_obj_set_style_arc_width(t->arc, max(6, d / 9), LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(t->arc, lv_color_hex(0x3A3F4B), LV_PART_MAIN);
    lv_obj_set_style_arc_color(t->arc, t->farbeAn, LV_PART_INDICATOR);
    lv_obj_align(t->arc, LV_ALIGN_TOP_MID, 0, 2);
    t->lbl = lv_label_create(t->obj);
    lv_obj_set_style_text_font(t->lbl, fontOf(c.def["schrift"] | (d > 120 ? 28 : 20)), 0);
    lv_obj_set_style_text_color(t->lbl, colorOr(c.def["textfarbe"], th.text), 0);
    lv_label_set_text(t->lbl, "\xE2\x80\x93");
    lv_obj_align_to(t->lbl, t->arc, LV_ALIGN_CENTER, 0, 0);
    if (titel.length()) {
      lv_obj_t *tl = lv_label_create(t->obj);
      lv_obj_set_style_text_font(tl, &kw_font_14, 0);
      lv_obj_set_style_text_color(tl, colorOr(c.def["titelfarbe"], th.textDim), 0);
      lv_label_set_text(tl, titel.c_str());
      lv_obj_align(tl, LV_ALIGN_BOTTOM_MID, 0, -2);
    }
  } else if (ty == "d_led") {  // Statuslampe
    mkBase(t, c, t->def["aktion"]["typ"].is<const char *>());
    t->farbeAn = colorOr(c.def["farbe_an"], lv_color_hex(0x30A46C));
    t->farbeAus = colorOr(c.def["farbe_aus"], lv_color_hex(0x3A3F4B));
    String txt = c.def["text"] | "";
    int d = min(c.h - 8, txt.length() ? c.h - 8 : c.w - 8);
    d = max(8, min(d, 64));
    t->dot = lv_obj_create(t->obj);
    lv_obj_remove_style_all(t->dot);
    lv_obj_set_size(t->dot, d, d);
    lv_obj_set_style_radius(t->dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(t->dot, LV_OPA_COVER, 0);
    lv_obj_remove_flag(t->dot, LV_OBJ_FLAG_CLICKABLE);
    if (txt.length() || c.def["text_an"].is<const char *>()) {
      lv_obj_align(t->dot, LV_ALIGN_LEFT_MID, 4, 0);
      t->lbl = lv_label_create(t->obj);
      lv_obj_set_style_text_font(t->lbl, fontOf(c.def["schrift"] | 20), 0);
      lv_obj_set_style_text_color(t->lbl, colorOr(c.def["textfarbe"], th.text), 0);
      lv_obj_set_width(t->lbl, c.w - d - 16);
      lv_label_set_long_mode(t->lbl, LV_LABEL_LONG_DOT);
      lv_obj_align(t->lbl, LV_ALIGN_LEFT_MID, d + 12, 0);
    } else {
      lv_obj_center(t->dot);
    }
    setOn(t, false);
  } else if (ty == "d_diagramm") {  // Verlauf der letzten Werte
    mkBase(t, c, false);
    String titel = c.def["titel"] | "";
    t->lbl = lv_label_create(t->obj);
    lv_obj_set_style_text_font(t->lbl, &kw_font_20, 0);
    lv_obj_set_style_text_color(t->lbl, colorOr(c.def["textfarbe"], th.text), 0);
    lv_label_set_text(t->lbl, "");
    lv_obj_align(t->lbl, LV_ALIGN_TOP_RIGHT, -6, 2);
    if (titel.length()) {
      lv_obj_t *tl = lv_label_create(t->obj);
      lv_obj_set_style_text_font(tl, &kw_font_14, 0);
      lv_obj_set_style_text_color(tl, colorOr(c.def["titelfarbe"], th.textDim), 0);
      lv_label_set_text(tl, titel.c_str());
      lv_obj_align(tl, LV_ALIGN_TOP_LEFT, 6, 6);
    }
    t->chart = lv_chart_create(t->obj);
    lv_obj_set_size(t->chart, c.w - 12, max(20, c.h - 34));
    lv_obj_align(t->chart, LV_ALIGN_BOTTOM_MID, 0, -4);
    lv_chart_set_type(t->chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(t->chart, constrain((int)(c.def["punkte"] | 60), 5, 240));
    lv_chart_set_div_line_count(t->chart, 3, 0);
    lv_obj_set_style_bg_opa(t->chart, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(t->chart, 0, 0);
    lv_obj_set_style_pad_all(t->chart, 2, 0);
    lv_obj_set_style_line_color(t->chart, lv_color_hex(0x3A3F4B), LV_PART_MAIN);
    lv_obj_set_style_size(t->chart, 0, 0, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(t->chart, 2, LV_PART_ITEMS);
    lv_obj_remove_flag(t->chart, LV_OBJ_FLAG_CLICKABLE);
    t->ser = lv_chart_add_series(t->chart, t->farbeAn, LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_all_value(t->chart, t->ser, LV_CHART_POINT_NONE);
  } else if (ty == "d_stepper") {  // Sollwert mit − und +
    mkBase(t, c, false);
    if (!t->hatFarbe) {
      lv_obj_set_style_bg_color(t->obj, th.card, 0);
      lv_obj_set_style_bg_opa(t->obj, LV_OPA_COVER, 0);
      lv_obj_set_style_radius(t->obj, c.def["radius"] | 12, 0);
    }
    t->vmin = c.def["min"] | 0;
    t->vmax = c.def["max"] | 100;
    t->schritt = c.def["schritt"] | 1.0f;
    if (t->schritt <= 0) t->schritt = 1;
    t->wert = c.def["start"] | (float)t->vmin;
    int bw = min(c.h - 8, c.w / 4);
    for (int i = 0; i < 2; i++) {
      lv_obj_t *b = lv_button_create(t->obj);
      lv_obj_set_size(b, bw, c.h - 8);
      lv_obj_align(b, i ? LV_ALIGN_RIGHT_MID : LV_ALIGN_LEFT_MID, i ? -4 : 4, 0);
      lv_obj_set_style_bg_color(b, t->farbeAn, 0);
      lv_obj_set_style_radius(b, 10, 0);
      lv_obj_t *l = lv_label_create(b);
      lv_obj_set_style_text_font(l, &kw_font_28, 0);
      lv_label_set_text(l, i ? ICO_PLUS : ICO_MINUS);
      lv_obj_center(l);
      lv_obj_add_event_cb(b, i ? (lv_event_cb_t)[](lv_event_t *e) { onStep((DTile *)lv_event_get_user_data(e), 1); }
                               : (lv_event_cb_t)[](lv_event_t *e) { onStep((DTile *)lv_event_get_user_data(e), -1); },
                          LV_EVENT_CLICKED, t);
    }
    String titel = c.def["text"] | "";
    t->lbl = lv_label_create(t->obj);
    lv_obj_set_style_text_font(t->lbl, fontOf(c.def["schrift"] | (c.h >= 80 ? 28 : 20)), 0);
    lv_obj_set_style_text_color(t->lbl, colorOr(c.def["textfarbe"], th.text), 0);
    lv_obj_align(t->lbl, LV_ALIGN_CENTER, 0, titel.length() && c.h >= 60 ? 8 : 0);
    stepperZeigen(t);
    if (titel.length() && c.h >= 60) {
      lv_obj_t *tl = lv_label_create(t->obj);
      lv_obj_set_style_text_font(tl, &kw_font_14, 0);
      lv_obj_set_style_text_color(tl, colorOr(c.def["titelfarbe"], th.textDim), 0);
      lv_label_set_text(tl, titel.c_str());
      lv_obj_align(tl, LV_ALIGN_TOP_MID, 0, 4);
    }
  } else if (ty == "d_wetter") {  // Wetter von Open-Meteo (Internet nötig)
    mkBase(t, c, true);
    if (!t->hatFarbe) {
      lv_obj_set_style_bg_color(t->obj, th.card, 0);
      lv_obj_set_style_bg_opa(t->obj, LV_OPA_COVER, 0);
      lv_obj_set_style_radius(t->obj, c.def["radius"] | 12, 0);
    }
    lv_color_t tf = colorOr(c.def["textfarbe"], th.text);
    bool gross = c.h >= 110;
    t->icon = lv_label_create(t->obj);
    lv_obj_set_style_text_font(t->icon, gross ? &kw_font_64 : &kw_font_28, 0);
    lv_obj_set_style_text_color(t->icon, th.accent, 0);
    lv_label_set_text(t->icon, ICO_CLOUD);
    lv_obj_align(t->icon, LV_ALIGN_LEFT_MID, 8, 0);
    t->lbl = lv_label_create(t->obj);
    lv_obj_set_style_text_font(t->lbl, gross ? &kw_font_64 : &kw_font_28, 0);
    lv_obj_set_style_text_color(t->lbl, tf, 0);
    lv_label_set_text(t->lbl, "--\xC2\xB0");
    lv_obj_align(t->lbl, LV_ALIGN_LEFT_MID, gross ? 84 : 44, gross && c.w < 260 ? -14 : 0);
    if (c.w >= 200 || gross) {
      t->sub = lv_label_create(t->obj);
      lv_obj_set_style_text_font(t->sub, &kw_font_14, 0);
      lv_obj_set_style_text_color(t->sub, colorOr(c.def["titelfarbe"], th.textDim), 0);
      lv_label_set_text(t->sub, c.def["ort"] | "");
      if (gross && c.w < 260) lv_obj_align(t->sub, LV_ALIGN_BOTTOM_LEFT, 84, -8);
      else lv_obj_align(t->sub, LV_ALIGN_RIGHT_MID, -8, 0);
    }
    t->intervall = 15 * 60000UL;
    t->pollAm = millis() + 2000;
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
  dgen++;
  for (DTile *t : dts) {
    if (t->pix) heap_caps_free(t->pix);
    delete t;
  }
  dts.clear();
}

static void poll(DTile *t) {
  t->pollLaeuft = true;
  t->pollAm = millis() + t->intervall;
  uint32_t g = dgen;
  if (t->typ == "d_wetter") {
    if (!http_async("GET", wetterUrl(t), "", [t, g](int code, const String &body) {
          if (g != dgen) return;
          t->pollLaeuft = false;
          if (code == 200) wetterZeigen(t, body);
          else t->pollAm = millis() + 60000;  // später nochmal
        }))
      t->pollLaeuft = false;
    return;
  }
  JsonObjectConst q = t->def["quelle"];
  String key = q["schluessel"] | "";
  if (!http_async(q["methode"] | "GET", fill(q["url"] | "", "", t->on), fill(q["body"] | "", "", t->on), [t, g, key](int code, const String &body) {
        if (g != dgen) return;
        t->pollLaeuft = false;
        if (code > 0 && code < 400) showValue(t, jsonKey(body, key));
      }, q["kopf"] | ""))
    t->pollLaeuft = false;
}

void dtiles_loop() {
  uint32_t now = millis();
  // Stepper: Wert nach dem letzten Tippen senden
  for (DTile *t : dts)
    if (t->sendeAm && (int32_t)(now - t->sendeAm) >= 0) {
      t->sendeAm = 0;
      t->lastSend = now;
      runAction(t, num(t->wert));
    }
  // HTTP-Quellen und Wetter abfragen (höchstens eine neue Anfrage pro Durchlauf, nur mit WLAN)
  if (net_ok() && http_pending() < 4)
    for (DTile *t : dts)
      if (t->pollAm && !t->pollLaeuft && (int32_t)(now - t->pollAm) >= 0 && !ui_saver_active()) {
        poll(t);
        break;
      }
  static uint32_t last = 0;
  if (now - last < 1000) return;
  last = now;
  for (DTile *t : dts)
    if (t->typ == "d_uhr") clockUpdate(t);
}
