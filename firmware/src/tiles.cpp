// Kacheln: alle Element-Typen des Layouts
#include "kw.h"
#include <time.h>
#include <memory>

struct Tile {
  String type, entity, domain, name, attribute, service, unit;
  JsonDocument data;  // Dienst-Daten (taste)
  int target = 0;     // seite
  int w = 0, h = 0;
  uint32_t interval = 10000, lastFetch = 0;
  bool fetchedOnce = false;
  lv_obj_t *card = nullptr, *icon = nullptr, *title = nullptr, *value = nullptr, *sub = nullptr;
  lv_obj_t *slider = nullptr, *img = nullptr, *btnMode = nullptr;
  const char *iconOn = ICO_POWER, *iconOff = ICO_POWER;
  lv_image_dsc_t dsc{};
  uint16_t *pix = nullptr;
  String path;                       // Bild: Pfad in HA (statt Kamera-Proxy)
  std::vector<String> ents;          // Graph: Entitäten / Statistiken
  uint16_t hours = 24;               // Graph: Zeitraum
  bool stats = false, busy = false;  // Graph: Statistik statt Verlauf, Abfrage läuft
  lv_obj_t *chart = nullptr;
  lv_chart_series_t *ser[4] = {};
  float vmin = 0, vmax = 100;        // Gauge
};

uint32_t tiles_gen = 1;

static std::vector<Tile *> tiles;
static lv_obj_t *dlg = nullptr;     // Detail-Dialog (Licht, Alarm)
static Tile *dlgTile = nullptr;
static lv_obj_t *dlgSlider = nullptr, *dlgCt = nullptr, *dlgCode = nullptr;
static String dlgCodeStr;

// ---------------- Hilfen ----------------
static String domainOf(const String &id) {
  int p = id.indexOf('.');
  return p > 0 ? id.substring(0, p) : String("");
}

static const char *iconByName(const char *n, const char *def) {
  struct M { const char *n, *i; };
  static const M m[] = {{"licht", ICO_LIGHT},   {"schalter", ICO_POWER},  {"steckdose", ICO_PLUG},  {"ventilator", ICO_FAN},
                        {"temperatur", ICO_TEMP}, {"feuchte", ICO_DROP},   {"sonne", ICO_SUN},       {"mond", ICO_MOON},
                        {"wolke", ICO_CLOUD},    {"haus", ICO_HOME},       {"feuer", ICO_FIRE},      {"heizung", ICO_FIRE},
                        {"schloss", ICO_LOCK},   {"schild", ICO_SHIELD},   {"alarm", ICO_SHIELD},    {"kamera", ICO_CAMERA},
                        {"video", ICO_VIDEO},    {"szene", ICO_SCENE},     {"musik", ICO_PLAY},      {"glocke", ICO_BELL},
                        {"info", ICO_INFO},      {"wlan", ICO_WIFI},       {"zahnrad", ICO_GEAR},    {"farbe", ICO_PALETTE},
                        {"energie", ICO_BOLT},   {"strom", ICO_BOLT},      {"schnee", ICO_SNOW},     {"rollo", ICO_BARS},
                        {"warnung", ICO_WARN},   {"wind", ICO_WIND},       {"regen", ICO_RAIN},      {"pfeil", ICO_RIGHT}};
  if (!n || !*n) return def;
  for (auto &x : m)
    if (!strcmp(x.n, n)) return x.i;
  return def;
}

static const char *weatherIcon(const String &c) {
  if (c == "sunny") return ICO_SUN;
  if (c == "clear-night") return ICO_MOON;
  if (c == "partlycloudy") return ICO_CLOUD_SUN;
  if (c == "cloudy") return ICO_CLOUD;
  if (c == "rainy") return ICO_RAIN;
  if (c == "pouring") return ICO_POUR;
  if (c == "snowy" || c == "snowy-rainy" || c == "hail") return ICO_SNOW;
  if (c.startsWith("lightning")) return ICO_BOLT;
  if (c == "fog") return ICO_FOG;
  if (c.startsWith("windy")) return ICO_WIND;
  return ICO_CLOUD;
}

static const char *weatherText(const String &c) {
  if (c == "sunny") return "Sonnig";
  if (c == "clear-night") return "Klar";
  if (c == "partlycloudy") return "Teils bewölkt";
  if (c == "cloudy") return "Bewölkt";
  if (c == "rainy") return "Regen";
  if (c == "pouring") return "Starkregen";
  if (c == "snowy") return "Schnee";
  if (c == "snowy-rainy") return "Schneeregen";
  if (c == "hail") return "Hagel";
  if (c.startsWith("lightning")) return "Gewitter";
  if (c == "fog") return "Nebel";
  if (c.startsWith("windy")) return "Windig";
  if (c == "exceptional") return "Unwetter";
  return "–";
}

static const char *hvacText(const String &m) {
  if (m == "off") return "Aus";
  if (m == "heat") return "Heizen";
  if (m == "cool") return "Kühlen";
  if (m == "heat_cool" || m == "auto") return "Automatik";
  if (m == "dry") return "Entfeuchten";
  if (m == "fan_only") return "Lüften";
  return m.c_str();
}

static const char *alarmText(const String &s) {
  if (s == "disarmed") return "Unscharf";
  if (s == "armed_home") return "Scharf (Zuhause)";
  if (s == "armed_away") return "Scharf (Abwesend)";
  if (s == "armed_night") return "Scharf (Nacht)";
  if (s == "armed_vacation") return "Scharf (Urlaub)";
  if (s == "armed_custom_bypass") return "Scharf (Benutzer)";
  if (s == "arming") return "Wird scharf …";
  if (s == "disarming") return "Wird entschärft …";
  if (s == "pending") return "Verzögerung …";
  if (s == "triggered") return "ALARM!";
  return "nicht verfügbar";
}

static const char *coverText(const String &s) {
  if (s == "open") return "offen";
  if (s == "closed") return "geschlossen";
  if (s == "opening") return "öffnet …";
  if (s == "closing") return "schließt …";
  if (s == "stopped") return "gestoppt";
  return "–";
}

static const char *mediaText(const String &s) {
  if (s == "playing") return "spielt";
  if (s == "paused") return "pausiert";
  if (s == "idle") return "bereit";
  if (s == "off") return "aus";
  if (s == "on") return "an";
  if (s == "standby") return "Standby";
  return "–";
}

static bool isOn(const String &s) {
  return s == "on" || s == "open" || s == "playing" || s == "home" || s == "unlocked" || s == "heat" || s == "cool" ||
         s == "heat_cool" || s == "auto";
}

static String fmtNum(double v, int dec) {
  char b[24];
  snprintf(b, sizeof(b), dec ? "%.1f" : "%.0f", v);
  String s = b;
  s.replace(".", ",");
  return s;
}

static lv_obj_t *mkLabel(lv_obj_t *p, const lv_font_t *f, lv_color_t c, const char *txt = "") {
  lv_obj_t *l = lv_label_create(p);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, c, 0);
  lv_label_set_text(l, txt);
  return l;
}

static lv_obj_t *mkButton(lv_obj_t *p, const char *txt, int w, int h) {
  lv_obj_t *b = lv_button_create(p);
  lv_obj_set_size(b, w, h);
  lv_obj_set_style_radius(b, 10, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_set_style_bg_color(b, th.dark ? lv_color_hex(0x2A303B) : lv_color_hex(0xE4E7EC), 0);
  lv_obj_set_style_text_color(b, th.text, 0);
  lv_obj_t *l = lv_label_create(b);
  lv_obj_set_style_text_font(l, &kw_font_20, 0);
  lv_label_set_text(l, txt);
  lv_obj_center(l);
  return b;
}

static void setOnLook(Tile *t, bool on) {
  lv_obj_set_style_bg_color(t->card, on ? th.cardOn : th.card, 0);
  if (t->icon) {
    lv_obj_set_style_text_color(t->icon, on ? th.accent : th.textDim, 0);
    lv_label_set_text(t->icon, on ? t->iconOn : t->iconOff);
  }
}

static bool tabActive(Tile *t) {
  lv_obj_t *tab = lv_obj_get_parent(t->card);
  lv_obj_t *cont = lv_obj_get_parent(tab);
  lv_obj_t *tv = lv_obj_get_parent(cont);
  return lv_obj_get_index(tab) == (int32_t)lv_tabview_get_tab_active(tv);
}

// ---------------- Grundkachel ----------------
static Tile *baseTile(const TileCtx &c, const char *defIcon) {
  Tile *t = new Tile();
  tiles.push_back(t);
  t->type = c.def["typ"] | "schalter";
  t->entity = c.def["entity"] | "";
  t->domain = domainOf(t->entity);
  t->name = c.def["name"] | "";
  t->attribute = c.def["attribut"] | "";
  t->unit = c.def["einheit"] | "";
  t->w = c.w;
  t->h = c.h;
  const char *ic = c.def["icon"] | "";
  t->iconOn = t->iconOff = iconByName(ic, defIcon);
  t->card = lv_obj_create(c.parent);
  lv_obj_set_size(t->card, c.w, c.h);
  lv_obj_set_style_bg_color(t->card, th.card, 0);
  lv_obj_set_style_bg_opa(t->card, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(t->card, 0, 0);
  lv_obj_set_style_radius(t->card, 14, 0);
  lv_obj_set_style_pad_all(t->card, 10, 0);
  lv_obj_set_style_shadow_width(t->card, 0, 0);
  lv_obj_remove_flag(t->card, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(t->card, LV_OBJ_FLAG_EVENT_BUBBLE);  // Wischen auf der Seite weiterhin möglich
  return t;
}

static void addIconName(Tile *t, bool withValue) {
  t->icon = mkLabel(t->card, &kw_font_28, th.textDim, t->iconOff);
  lv_obj_align(t->icon, LV_ALIGN_TOP_LEFT, 0, 0);
  t->title = mkLabel(t->card, &kw_font_14, th.textDim, t->name.c_str());
  lv_label_set_long_mode(t->title, LV_LABEL_LONG_DOT);
  lv_obj_set_width(t->title, t->w - 20);
  lv_obj_align(t->title, LV_ALIGN_BOTTOM_LEFT, 0, 0);
  if (withValue) {
    t->value = mkLabel(t->card, &kw_font_20, th.text, "–");
    lv_label_set_long_mode(t->value, LV_LABEL_LONG_DOT);
    lv_obj_set_width(t->value, t->w - 20);
    lv_obj_align(t->value, LV_ALIGN_BOTTOM_LEFT, 0, -18);
  }
}

static void nameFromEntity(Tile *t, const Entity &e) {
  if (t->name.length() || !t->title) return;
  const char *fn = e.attr["friendly_name"] | "";
  if (*fn) lv_label_set_text(t->title, fn);
}

// ---------------- Dialog (Licht / Alarm) ----------------
static void closeDlg() {
  if (dlg) lv_obj_delete(dlg);
  dlg = nullptr;
  dlgTile = nullptr;
  dlgSlider = dlgCt = dlgCode = nullptr;
}

static lv_obj_t *openDlg(Tile *t, const String &title) {
  closeDlg();
  dlgTile = t;
  dlg = lv_obj_create(lv_layer_top());
  lv_obj_set_size(dlg, LV_PCT(100), LV_PCT(100));
  lv_obj_set_style_bg_color(dlg, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(dlg, LV_OPA_60, 0);
  lv_obj_set_style_border_width(dlg, 0, 0);
  lv_obj_set_style_radius(dlg, 0, 0);
  lv_obj_add_event_cb(dlg, [](lv_event_t *e) {
    if (lv_event_get_target(e) == lv_event_get_current_target(e)) closeDlg();
  }, LV_EVENT_CLICKED, nullptr);
  lv_obj_t *card = lv_obj_create(dlg);
  lv_obj_set_width(card, LV_PCT(92));
  lv_obj_set_height(card, LV_SIZE_CONTENT);
  lv_obj_center(card);
  lv_obj_set_style_bg_color(card, th.card, 0);
  lv_obj_set_style_border_width(card, 0, 0);
  lv_obj_set_style_radius(card, 16, 0);
  lv_obj_set_style_pad_all(card, 14, 0);
  lv_obj_set_style_pad_row(card, 14, 0);
  lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
  lv_obj_t *head = lv_obj_create(card);
  lv_obj_remove_style_all(head);
  lv_obj_set_size(head, LV_PCT(100), 34);
  lv_obj_t *tl = mkLabel(head, &kw_font_20, th.text, title.c_str());
  lv_obj_align(tl, LV_ALIGN_LEFT_MID, 0, 0);
  lv_obj_t *x = mkButton(head, ICO_CLOSE, 40, 34);
  lv_obj_align(x, LV_ALIGN_RIGHT_MID, 0, 0);
  lv_obj_add_event_cb(x, [](lv_event_t *) { closeDlg(); }, LV_EVENT_CLICKED, nullptr);
  return card;
}

// ---------------- Licht ----------------
static const uint32_t PRESETS[] = {0xFF3B30, 0xFF9500, 0xFFCC00, 0x34C759, 0x00C7BE, 0x007AFF, 0xAF52DE, 0xFF2D92};

static bool supports(const Entity *e, const char *mode) {
  if (!e) return false;
  for (JsonVariantConst m : e->attr["supported_color_modes"].as<JsonArrayConst>())
    if (!strcmp(m | "", mode)) return true;
  return false;
}

static void lightDialog(Tile *t) {
  const Entity *e = ha_get(t->entity);
  String title = t->name.length() ? t->name : String(e ? (const char *)(e->attr["friendly_name"] | t->entity.c_str()) : t->entity.c_str());
  lv_obj_t *card = openDlg(t, title);
  bool dimmable = e && (e->attr["supported_color_modes"].size() > 0) && !supports(e, "onoff");
  if (dimmable) {
    mkLabel(card, &kw_font_14, th.textDim, "Helligkeit");
    dlgSlider = lv_slider_create(card);
    lv_obj_set_width(dlgSlider, LV_PCT(100));
    lv_obj_set_height(dlgSlider, 26);
    lv_slider_set_range(dlgSlider, 1, 100);
    int b = e && e->state == "on" ? ((int)(e->attr["brightness"] | 0) * 100 + 127) / 255 : 0;
    lv_slider_set_value(dlgSlider, max(1, b), LV_ANIM_OFF);
    lv_obj_add_event_cb(dlgSlider, [](lv_event_t *ev) {
      if (!dlgTile) return;
      JsonDocument d;
      d["brightness_pct"] = lv_slider_get_value(dlgSlider);
      ha_call("light", "turn_on", dlgTile->entity, d.as<JsonObjectConst>());
    }, LV_EVENT_RELEASED, nullptr);
  }
  if (supports(e, "color_temp")) {
    mkLabel(card, &kw_font_14, th.textDim, "Farbtemperatur (warm – kalt)");
    dlgCt = lv_slider_create(card);
    lv_obj_set_width(dlgCt, LV_PCT(100));
    lv_obj_set_height(dlgCt, 26);
    int mn = e->attr["min_color_temp_kelvin"] | 2000, mx = e->attr["max_color_temp_kelvin"] | 6500;
    lv_slider_set_range(dlgCt, mn, mx);
    lv_slider_set_value(dlgCt, e->attr["color_temp_kelvin"] | (mn + mx) / 2, LV_ANIM_OFF);
    lv_obj_add_event_cb(dlgCt, [](lv_event_t *) {
      if (!dlgTile) return;
      JsonDocument d;
      d["color_temp_kelvin"] = lv_slider_get_value(dlgCt);
      ha_call("light", "turn_on", dlgTile->entity, d.as<JsonObjectConst>());
    }, LV_EVENT_RELEASED, nullptr);
  }
  if (supports(e, "hs") || supports(e, "rgb") || supports(e, "rgbw") || supports(e, "rgbww") || supports(e, "xy")) {
    mkLabel(card, &kw_font_14, th.textDim, "Farbe");
    lv_obj_t *row = lv_obj_create(card);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_column(row, 8, 0);
    lv_obj_set_style_pad_row(row, 8, 0);
    for (uint32_t c : PRESETS) {
      lv_obj_t *b = lv_button_create(row);
      lv_obj_set_size(b, 44, 44);
      lv_obj_set_style_radius(b, 22, 0);
      lv_obj_set_style_bg_color(b, lv_color_hex(c), 0);
      lv_obj_add_event_cb(b, [](lv_event_t *ev) {
        if (!dlgTile) return;
        uint32_t c = (uint32_t)(uintptr_t)lv_event_get_user_data(ev);
        JsonDocument d;
        JsonArray rgb = d["rgb_color"].to<JsonArray>();
        rgb.add((c >> 16) & 255);
        rgb.add((c >> 8) & 255);
        rgb.add(c & 255);
        ha_call("light", "turn_on", dlgTile->entity, d.as<JsonObjectConst>());
      }, LV_EVENT_CLICKED, (void *)(uintptr_t)c);
    }
  }
  lv_obj_t *row = lv_obj_create(card);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, LV_PCT(100), 46);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(row, 10, 0);
  lv_obj_t *on = mkButton(row, "An", 10, 46);
  lv_obj_set_flex_grow(on, 1);
  lv_obj_add_event_cb(on, [](lv_event_t *) { if (dlgTile) ha_call("light", "turn_on", dlgTile->entity); }, LV_EVENT_CLICKED, nullptr);
  lv_obj_t *off = mkButton(row, "Aus", 10, 46);
  lv_obj_set_flex_grow(off, 1);
  lv_obj_add_event_cb(off, [](lv_event_t *) { if (dlgTile) ha_call("light", "turn_off", dlgTile->entity); }, LV_EVENT_CLICKED, nullptr);
}

// ---------------- Schalter / Licht ----------------
static void toggleCb(lv_event_t *e) {
  Tile *t = (Tile *)lv_event_get_user_data(e);
  if (t->domain == "lock") {
    const Entity *en = ha_get(t->entity);
    ha_call("lock", en && en->state == "locked" ? "unlock" : "lock", t->entity);
  } else {
    ha_call("homeassistant", "toggle", t->entity);
  }
}

static lv_obj_t *tileSwitch(const TileCtx &c, bool light) {
  Tile *t = baseTile(c, light ? ICO_LIGHT : ICO_POWER);
  if (!light && !(c.def["icon"].is<const char *>())) {
    if (t->domain == "fan") t->iconOn = t->iconOff = ICO_FAN;
    else if (t->domain == "lock") { t->iconOn = ICO_UNLOCK; t->iconOff = ICO_LOCK; }
    else { t->iconOn = ICO_TOGGLE_ON; t->iconOff = ICO_TOGGLE_OFF; }
  }
  addIconName(t, true);
  if (String(c.def["aktion"] | "") != "keine") lv_obj_add_event_cb(t->card, toggleCb, LV_EVENT_SHORT_CLICKED, t);
  if (light || t->domain == "light")
    lv_obj_add_event_cb(t->card, [](lv_event_t *e) { lightDialog((Tile *)lv_event_get_user_data(e)); }, LV_EVENT_LONG_PRESSED, t);
  ha_watch(t->entity, [t](const String &, const Entity &e) {
    nameFromEntity(t, e);
    bool on = isOn(e.state);
    if (t->domain == "lock") on = e.state == "unlocked";
    setOnLook(t, on);
    String v = fmt_state(&e);
    if (t->domain == "light" && e.state == "on" && e.attr["brightness"].is<int>())
      v = String(((int)e.attr["brightness"] * 100 + 127) / 255) + " %";
    if (t->domain == "lock") v = e.state == "locked" ? "verriegelt" : (e.state == "unlocked" ? "offen" : fmt_state(&e));
    lv_label_set_text(t->value, v.c_str());
  });
  return t->card;
}

// ---------------- Sensor ----------------
static lv_obj_t *tileSensor(const TileCtx &c) {
  Tile *t = baseTile(c, ICO_INFO);
  if (!c.def["icon"].is<const char *>()) t->iconOn = t->iconOff = ICO_INFO;
  addIconName(t, true);
  lv_obj_set_style_text_font(t->value, c.h >= 120 ? &kw_font_28 : &kw_font_20, 0);
  lv_obj_align(t->value, LV_ALIGN_BOTTOM_LEFT, 0, -18);
  ha_watch(t->entity, [t](const String &, const Entity &e) {
    nameFromEntity(t, e);
    // Icon nach Geräteklasse, falls keins vorgegeben
    String dc = e.attr["device_class"] | "";
    if (t->iconOff == ICO_INFO) {
      if (dc == "temperature") t->iconOn = t->iconOff = ICO_TEMP;
      else if (dc == "humidity") t->iconOn = t->iconOff = ICO_DROP;
      else if (dc == "power" || dc == "energy" || dc == "voltage" || dc == "current") t->iconOn = t->iconOff = ICO_BOLT;
      else if (dc == "illuminance") t->iconOn = t->iconOff = ICO_SUN;
    }
    setOnLook(t, false);
    String v;
    if (t->attribute.length()) {
      JsonVariantConst a = e.attr[t->attribute];
      if (a.is<float>()) v = fmtNum(a.as<float>(), fabs(a.as<float>() - round(a.as<float>())) > 0.01);
      else v = a.as<String>();
      if (t->unit.length()) v += " " + t->unit;
    } else {
      v = fmt_state(&e);
      if (t->unit.length() && !(e.attr["unit_of_measurement"].is<const char *>())) v += " " + t->unit;
    }
    lv_label_set_text(t->value, v.c_str());
  });
  return t->card;
}

// ---------------- Szene / Skript / Taste / Seite ----------------
static void runCb(lv_event_t *e) {
  Tile *t = (Tile *)lv_event_get_user_data(e);
  if (t->type == "seite") { layout_set_page(t->target); return; }
  if (t->service.length()) {
    int p = t->service.indexOf('.');
    if (p > 0) ha_call(t->service.substring(0, p), t->service.substring(p + 1), t->entity, t->data.as<JsonObjectConst>());
    return;
  }
  if (t->domain == "scene") ha_call("scene", "turn_on", t->entity);
  else if (t->domain == "script") ha_call("script", "turn_on", t->entity);
  else if (t->domain == "button" || t->domain == "input_button") ha_call(t->domain, "press", t->entity);
  else if (t->domain == "automation") ha_call("automation", "trigger", t->entity);
  else ha_call("homeassistant", "toggle", t->entity);
}

static lv_obj_t *tileAction(const TileCtx &c) {
  Tile *t = baseTile(c, ICO_SCENE);
  t->service = c.def["dienst"] | "";
  t->target = c.def["ziel"] | 0;
  if (c.def["daten"].is<JsonObjectConst>()) t->data.set(c.def["daten"]);
  if (t->type == "seite" && !c.def["icon"].is<const char *>()) t->iconOn = t->iconOff = ICO_RIGHT;
  addIconName(t, false);
  lv_obj_set_style_text_color(t->icon, th.accent, 0);
  lv_obj_set_style_bg_color(t->card, th.cardOn, LV_STATE_PRESSED);
  lv_obj_add_event_cb(t->card, runCb, LV_EVENT_CLICKED, t);
  if (t->entity.length() && !t->name.length())
    ha_watch(t->entity, [t](const String &, const Entity &e) { nameFromEntity(t, e); });
  return t->card;
}

// ---------------- Thermostat ----------------
static void climateStep(Tile *t, float dir) {
  const Entity *e = ha_get(t->entity);
  if (!e) return;
  float step = e->attr["target_temp_step"] | 0.5f;
  float cur = e->attr["temperature"] | 20.0f;
  float mn = e->attr["min_temp"] | 5.0f, mx = e->attr["max_temp"] | 30.0f;
  JsonDocument d;
  d["temperature"] = constrain(cur + dir * step, mn, mx);
  ha_call("climate", "set_temperature", t->entity, d.as<JsonObjectConst>());
}

static lv_obj_t *tileClimate(const TileCtx &c) {
  Tile *t = baseTile(c, ICO_TEMP);
  addIconName(t, true);
  lv_obj_set_style_text_font(t->value, &kw_font_28, 0);
  lv_obj_align(t->value, LV_ALIGN_TOP_LEFT, 40, -2);
  t->sub = mkLabel(t->card, &kw_font_14, th.textDim, "");
  lv_obj_align(t->sub, LV_ALIGN_TOP_LEFT, 40, 32);
  lv_obj_t *minus = mkButton(t->card, ICO_MINUS, 46, 40);
  lv_obj_align(minus, LV_ALIGN_BOTTOM_RIGHT, -54, 0);
  lv_obj_add_event_cb(minus, [](lv_event_t *e) { climateStep((Tile *)lv_event_get_user_data(e), -1); }, LV_EVENT_CLICKED, t);
  lv_obj_t *plus = mkButton(t->card, ICO_PLUS, 46, 40);
  lv_obj_align(plus, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
  lv_obj_add_event_cb(plus, [](lv_event_t *e) { climateStep((Tile *)lv_event_get_user_data(e), 1); }, LV_EVENT_CLICKED, t);
  lv_obj_set_width(t->title, t->w - 130);
  if (c.h >= 150) {
    t->btnMode = mkButton(t->card, "Modus", 110, 36);
    lv_obj_align(t->btnMode, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_add_event_cb(t->btnMode, [](lv_event_t *ev) {
      Tile *t = (Tile *)lv_event_get_user_data(ev);
      const Entity *e = ha_get(t->entity);
      if (!e) return;
      JsonArrayConst modes = e->attr["hvac_modes"];
      if (!modes.size()) return;
      size_t i = 0;
      for (; i < modes.size(); i++)
        if (e->state == (const char *)modes[i]) break;
      JsonDocument d;
      d["hvac_mode"] = modes[(i + 1) % modes.size()];
      ha_call("climate", "set_hvac_mode", t->entity, d.as<JsonObjectConst>());
    }, LV_EVENT_CLICKED, t);
  }
  ha_watch(t->entity, [t](const String &, const Entity &e) {
    nameFromEntity(t, e);
    setOnLook(t, e.state != "off" && e.state != "unavailable");
    if (e.attr["current_temperature"].is<float>())
      lv_label_set_text(t->value, (fmtNum(e.attr["current_temperature"].as<float>(), 1) + " °C").c_str());
    else lv_label_set_text(t->value, "–");
    String s = "Soll ";
    s += e.attr["temperature"].is<float>() ? fmtNum(e.attr["temperature"].as<float>(), 1) + " °C" : String("–");
    s += " · ";
    s += hvacText(e.state);
    lv_label_set_text(t->sub, s.c_str());
    if (t->btnMode) lv_label_set_text(lv_obj_get_child(t->btnMode, 0), hvacText(e.state));
  });
  return t->card;
}

// ---------------- Rollo ----------------
static lv_obj_t *tileCover(const TileCtx &c) {
  Tile *t = baseTile(c, ICO_BARS);
  addIconName(t, true);
  lv_obj_align(t->value, LV_ALIGN_TOP_LEFT, 40, 4);
  lv_obj_set_width(t->value, t->w - 60);
  int bw = min(56, (t->w - 20 - 16) / 3);
  const char *ic[] = {ICO_UP, ICO_STOP, ICO_DOWN};
  const char *sv[] = {"open_cover", "stop_cover", "close_cover"};
  for (int i = 0; i < 3; i++) {
    lv_obj_t *b = mkButton(t->card, ic[i], bw, 40);
    lv_obj_align(b, LV_ALIGN_BOTTOM_RIGHT, -(2 - i) * (bw + 8), c.h >= 150 ? -40 : 0);
    lv_obj_set_user_data(b, (void *)sv[i]);
    lv_obj_add_event_cb(b, [](lv_event_t *e) {
      Tile *t = (Tile *)lv_event_get_user_data(e);
      ha_call("cover", (const char *)lv_obj_get_user_data((lv_obj_t *)lv_event_get_target(e)), t->entity);
    }, LV_EVENT_CLICKED, t);
  }
  if (c.h >= 150) {
    t->slider = lv_slider_create(t->card);
    lv_obj_set_size(t->slider, t->w - 40, 18);
    lv_obj_align(t->slider, LV_ALIGN_BOTTOM_MID, 0, -4);
    lv_slider_set_range(t->slider, 0, 100);
    lv_obj_add_event_cb(t->slider, [](lv_event_t *e) {
      Tile *t = (Tile *)lv_event_get_user_data(e);
      JsonDocument d;
      d["position"] = lv_slider_get_value(t->slider);
      ha_call("cover", "set_cover_position", t->entity, d.as<JsonObjectConst>());
    }, LV_EVENT_RELEASED, t);
    lv_obj_align(t->title, LV_ALIGN_TOP_LEFT, 40, 30);
  } else {
    lv_obj_set_width(t->title, t->w - 3 * (bw + 8) - 20);
  }
  ha_watch(t->entity, [t](const String &, const Entity &e) {
    nameFromEntity(t, e);
    setOnLook(t, e.state == "open" || e.state == "opening");
    String v = coverText(e.state);
    if (e.attr["current_position"].is<int>()) v += " · " + String((int)e.attr["current_position"]) + " %";
    lv_label_set_text(t->value, v.c_str());
    if (t->slider && !lv_obj_has_state(t->slider, LV_STATE_PRESSED))
      lv_slider_set_value(t->slider, e.attr["current_position"] | 0, LV_ANIM_ON);
  });
  return t->card;
}

// ---------------- Mediaplayer ----------------
static lv_obj_t *tileMedia(const TileCtx &c) {
  Tile *t = baseTile(c, ICO_PLAY);
  addIconName(t, true);
  lv_obj_align(t->value, LV_ALIGN_TOP_LEFT, 40, 0);
  lv_obj_set_width(t->value, t->w - 60);
  t->sub = mkLabel(t->card, &kw_font_14, th.textDim, "");
  lv_label_set_long_mode(t->sub, LV_LABEL_LONG_DOT);
  lv_obj_set_width(t->sub, t->w - 60);
  lv_obj_align(t->sub, LV_ALIGN_TOP_LEFT, 40, 26);
  int bw = min(56, (t->w - 20 - 16) / 3);
  const char *ic[] = {ICO_PREV, ICO_PLAY, ICO_NEXT};
  const char *sv[] = {"media_previous_track", "media_play_pause", "media_next_track"};
  bool big = c.h >= 150;
  for (int i = 0; i < 3; i++) {
    lv_obj_t *b = mkButton(t->card, ic[i], bw, 40);
    lv_obj_align(b, big ? LV_ALIGN_BOTTOM_MID : LV_ALIGN_BOTTOM_RIGHT, big ? (i - 1) * (bw + 8) : -(2 - i) * (bw + 8), big ? -34 : 0);
    if (i == 1) t->btnMode = b;
    lv_obj_set_user_data(b, (void *)sv[i]);
    lv_obj_add_event_cb(b, [](lv_event_t *e) {
      Tile *t = (Tile *)lv_event_get_user_data(e);
      ha_call("media_player", (const char *)lv_obj_get_user_data((lv_obj_t *)lv_event_get_target(e)), t->entity);
    }, LV_EVENT_CLICKED, t);
  }
  if (big) {
    t->slider = lv_slider_create(t->card);
    lv_obj_set_size(t->slider, t->w - 40, 18);
    lv_obj_align(t->slider, LV_ALIGN_BOTTOM_MID, 0, -4);
    lv_slider_set_range(t->slider, 0, 100);
    lv_obj_add_event_cb(t->slider, [](lv_event_t *e) {
      Tile *t = (Tile *)lv_event_get_user_data(e);
      JsonDocument d;
      d["volume_level"] = lv_slider_get_value(t->slider) / 100.0;
      ha_call("media_player", "volume_set", t->entity, d.as<JsonObjectConst>());
    }, LV_EVENT_RELEASED, t);
    lv_obj_add_flag(t->title, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(t->title, LV_OBJ_FLAG_HIDDEN);
  }
  ha_watch(t->entity, [t](const String &, const Entity &e) {
    setOnLook(t, e.state == "playing");
    String title = e.attr["media_title"] | "";
    String artist = e.attr["media_artist"] | "";
    String name = t->name.length() ? t->name : String(e.attr["friendly_name"] | "");
    lv_label_set_text(t->value, title.length() ? title.c_str() : name.c_str());
    String s = artist.length() ? artist : String(mediaText(e.state));
    if (title.length() && name.length()) s += " · " + name;
    lv_label_set_text(t->sub, s.c_str());
    lv_label_set_text(lv_obj_get_child(t->btnMode, 0), e.state == "playing" ? ICO_PAUSE : ICO_PLAY);
    if (t->slider && !lv_obj_has_state(t->slider, LV_STATE_PRESSED))
      lv_slider_set_value(t->slider, (int)((e.attr["volume_level"] | 0.0f) * 100), LV_ANIM_ON);
  });
  return t->card;
}

// ---------------- Kamera ----------------
static lv_obj_t *tileCamera(const TileCtx &c) {
  Tile *t = baseTile(c, ICO_CAMERA);
  lv_obj_set_style_pad_all(t->card, 0, 0);
  lv_obj_set_style_clip_corner(t->card, true, 0);
  t->path = c.def["bild"] | "";
  t->interval = (uint32_t)(c.def["intervall"] | (t->path.length() ? 3600 : 10)) * 1000;
  if (t->interval < 2000) t->interval = 2000;
  t->img = lv_image_create(t->card);
  lv_obj_set_size(t->img, c.w, c.h);
  lv_obj_center(t->img);
  t->pix = (uint16_t *)heap_caps_malloc(c.w * c.h * 2, MALLOC_CAP_SPIRAM);
  if (t->pix) {
    memset(t->pix, 0, c.w * c.h * 2);
    t->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    t->dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    t->dsc.header.w = c.w;
    t->dsc.header.h = c.h;
    t->dsc.header.stride = c.w * 2;
    t->dsc.data_size = c.w * c.h * 2;
    t->dsc.data = (const uint8_t *)t->pix;
    lv_image_set_src(t->img, &t->dsc);
  }
  t->title = mkLabel(t->card, &kw_font_14, lv_color_white(), t->name.length() ? t->name.c_str() : "");
  lv_obj_set_style_bg_color(t->title, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(t->title, LV_OPA_50, 0);
  lv_obj_set_style_pad_hor(t->title, 6, 0);
  lv_obj_align(t->title, LV_ALIGN_BOTTOM_LEFT, 6, -6);
  t->value = mkLabel(t->card, &kw_font_28, th.textDim, ICO_CAMERA);
  lv_obj_center(t->value);
  lv_obj_add_event_cb(t->card, [](lv_event_t *e) { ((Tile *)lv_event_get_user_data(e))->lastFetch = 0; }, LV_EVENT_CLICKED, t);
  if (t->entity.length())
    ha_watch(t->entity, [t](const String &, const Entity &e) {
      nameFromEntity(t, e);
      if (t->domain == "image") t->lastFetch = 0;  // Bild-Entität geändert -> neu laden
    });
  return t->card;
}

static void cameraFetch(Tile *t) {
  if (!t->pix || !ha_ok()) return;
  uint8_t *jpg = nullptr;
  size_t len = 0;
  int st = 0;
  String path = t->path.length() ? t->path
               : t->domain == "image" ? "/api/image_proxy/" + t->entity
               : "/api/camera_proxy/" + t->entity + "?width=" + String(t->w) + "&height=" + String(t->h);
  if (ha_http_get(path, nullptr, &jpg, &len, &st)) {
    if (board_jpg_to_rgb565(jpg, len, t->pix, t->w, t->h)) {
      lv_image_cache_drop(&t->dsc);
      lv_obj_invalidate(t->img);
      lv_obj_add_flag(t->value, LV_OBJ_FLAG_HIDDEN);
    }
    heap_caps_free(jpg);
  } else if (!t->fetchedOnce) {
    lv_label_set_text(t->value, ICO_WARN);
  }
  t->fetchedOnce = true;
}

// ---------------- Grundriss: Bild mit Punkten (Entitäten) ----------------
static lv_obj_t *tileFloor(const TileCtx &c) {
  lv_obj_t *o = tileCamera(c);
  Tile *t = tiles.back();
  int sz = 34;
  for (JsonObjectConst p : c.def["punkte"].as<JsonArrayConst>()) {
    String ent = p["entity"] | "";
    if (!ent.length()) continue;
    float x = p["x"] | 50.0f, y = p["y"] | 50.0f;
    lv_obj_t *b = lv_obj_create(t->card);
    lv_obj_set_size(b, sz, sz);
    lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, lv_color_white(), 0);
    lv_obj_set_style_bg_color(b, th.card, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_80, 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(b, (int)(x / 100 * c.w) - sz / 2, (int)(y / 100 * c.h) - sz / 2);
    String dom = domainOf(ent);
    const char *ic = iconByName(p["icon"] | "", dom == "light" ? ICO_LIGHT : dom == "sensor" || dom == "binary_sensor" ? ICO_INFO : ICO_POWER);
    lv_obj_t *l = mkLabel(b, &kw_font_14, th.textDim, ic);
    lv_obj_center(l);
    String *eid = new String(ent);  // lebt bis zum Neuaufbau (kleines Leck pro Layout, bewusst)
    bool tap = String(p["aktion"] | "") != "keine" && dom != "sensor" && dom != "binary_sensor";
    if (tap) lv_obj_add_event_cb(b, [](lv_event_t *e) {
      String &id = *(String *)lv_event_get_user_data(e);
      ha_call(domainOf(id) == "lock" ? "lock" : "homeassistant", "toggle", id);
    }, LV_EVENT_CLICKED, eid);
    bool showVal = p["wert"] | (dom == "sensor");
    ha_watch(ent, [b, l, ic, showVal, sz](const String &, const Entity &e) {
      bool on = isOn(e.state);
      lv_obj_set_style_bg_color(b, on ? th.accent : th.card, 0);
      lv_obj_set_style_text_color(l, on ? lv_color_white() : th.textDim, 0);
      if (showVal) {
        lv_label_set_text(l, fmt_state(&e).c_str());
        lv_obj_set_width(b, LV_SIZE_CONTENT);
        lv_obj_set_style_pad_hor(b, 6, 0);
        lv_obj_set_style_radius(b, sz / 2, 0);
      }
    });
  }
  return o;
}

// ---------------- Alarmanlage ----------------
static const char *keyMap[] = {"1", "2", "3", "\n", "4", "5", "6", "\n", "7", "8", "9", "\n", ICO_BACKSPACE, "0", ICO_CLOSE, ""};

static void alarmSend(const char *svc) {
  if (!dlgTile) return;
  JsonDocument d;
  if (dlgCodeStr.length()) d["code"] = dlgCodeStr;
  ha_call("alarm_control_panel", svc, dlgTile->entity, d.as<JsonObjectConst>());
  closeDlg();
}

static void alarmDialog(Tile *t) {
  const Entity *e = ha_get(t->entity);
  lv_obj_t *card = openDlg(t, t->name.length() ? t->name : String("Alarmanlage"));
  dlgCodeStr = "";
  bool needCode = e && !e->attr["code_format"].isNull();
  mkLabel(card, &kw_font_20, th.accent, e ? alarmText(e->state) : "–");
  if (needCode) {
    dlgCode = mkLabel(card, &kw_font_20, th.text, "Code eingeben");
    lv_obj_t *m = lv_buttonmatrix_create(card);
    lv_buttonmatrix_set_map(m, keyMap);
    lv_obj_set_size(m, LV_PCT(100), 200);
    lv_obj_add_event_cb(m, [](lv_event_t *ev) {
      lv_obj_t *m = (lv_obj_t *)lv_event_get_target(ev);
      const char *k = lv_buttonmatrix_get_button_text(m, lv_buttonmatrix_get_selected_button(m));
      if (!k) return;
      if (!strcmp(k, ICO_BACKSPACE)) { if (dlgCodeStr.length()) dlgCodeStr.remove(dlgCodeStr.length() - 1); }
      else if (!strcmp(k, ICO_CLOSE)) dlgCodeStr = "";
      else if (dlgCodeStr.length() < 12) dlgCodeStr += k;
      String s;
      for (size_t i = 0; i < dlgCodeStr.length(); i++) s += "\xE2\x80\xA2 ";
      lv_label_set_text(dlgCode, s.length() ? s.c_str() : "Code eingeben");
    }, LV_EVENT_VALUE_CHANGED, nullptr);
  }
  lv_obj_t *row = lv_obj_create(card);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, LV_PCT(100), 46);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(row, 8, 0);
  struct B { const char *t, *s; };
  static const B bs[] = {{"Zuhause", "alarm_arm_home"}, {"Weg", "alarm_arm_away"}, {"Aus", "alarm_disarm"}};
  for (auto &b : bs) {
    lv_obj_t *x = mkButton(row, b.t, 10, 46);
    lv_obj_set_flex_grow(x, 1);
    lv_obj_add_event_cb(x, [](lv_event_t *ev) { alarmSend((const char *)lv_event_get_user_data(ev)); }, LV_EVENT_CLICKED, (void *)b.s);
  }
}

static lv_obj_t *tileAlarm(const TileCtx &c) {
  Tile *t = baseTile(c, ICO_SHIELD);
  addIconName(t, true);
  lv_obj_add_event_cb(t->card, [](lv_event_t *e) { alarmDialog((Tile *)lv_event_get_user_data(e)); }, LV_EVENT_CLICKED, t);
  ha_watch(t->entity, [t](const String &, const Entity &e) {
    nameFromEntity(t, e);
    bool armed = e.state.startsWith("armed") || e.state == "triggered";
    setOnLook(t, armed);
    t->iconOn = e.state == "triggered" ? ICO_WARN : ICO_SHIELD;
    if (e.state == "triggered") lv_obj_set_style_bg_color(t->card, th.warn, 0);
    lv_label_set_text(t->icon, armed ? t->iconOn : t->iconOff);
    lv_label_set_text(t->value, alarmText(e.state));
  });
  return t->card;
}

// ---------------- Uhr ----------------
static lv_obj_t *tileClock(const TileCtx &c) {
  Tile *t = baseTile(c, ICO_INFO);
  t->value = mkLabel(t->card, c.h >= 150 && c.w >= 200 ? &kw_font_64 : &kw_font_28, th.text, "--:--");
  lv_obj_align(t->value, LV_ALIGN_CENTER, 0, -10);
  t->sub = mkLabel(t->card, &kw_font_14, th.textDim, "");
  lv_obj_align(t->sub, LV_ALIGN_BOTTOM_MID, 0, 0);
  return t->card;
}

static void clockUpdate(Tile *t) {
  static const char *WT[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};
  static const char *MO[] = {"Jan.", "Feb.", "März", "Apr.", "Mai", "Juni", "Juli", "Aug.", "Sep.", "Okt.", "Nov.", "Dez."};
  struct tm tm;
  if (!time_ok() || !getLocalTime(&tm, 0)) return;
  char b[8];
  strftime(b, sizeof(b), "%H:%M", &tm);
  lv_label_set_text(t->value, b);
  lv_label_set_text_fmt(t->sub, "%s, %d. %s %d", WT[tm.tm_wday], tm.tm_mday, MO[tm.tm_mon], tm.tm_year + 1900);
}

// ---------------- Wetter ----------------
static lv_obj_t *tileWeather(const TileCtx &c) {
  Tile *t = baseTile(c, ICO_CLOUD_SUN);
  addIconName(t, true);
  lv_obj_set_style_text_color(t->icon, th.accent, 0);
  lv_obj_set_style_text_font(t->value, &kw_font_28, 0);
  lv_obj_align(t->value, LV_ALIGN_TOP_LEFT, 44, -2);
  t->sub = mkLabel(t->card, &kw_font_14, th.textDim, "");
  lv_obj_set_width(t->sub, t->w - 20);
  lv_label_set_long_mode(t->sub, LV_LABEL_LONG_DOT);
  lv_obj_align(t->sub, LV_ALIGN_BOTTOM_LEFT, 0, -18);
  ha_watch(t->entity, [t](const String &, const Entity &e) {
    nameFromEntity(t, e);
    lv_label_set_text(t->icon, weatherIcon(e.state));
    String unit = e.attr["temperature_unit"] | "°C";
    if (e.attr["temperature"].is<float>())
      lv_label_set_text(t->value, (fmtNum(e.attr["temperature"].as<float>(), 1) + " " + unit).c_str());
    String s = weatherText(e.state);
    if (e.attr["humidity"].is<float>()) s += " · " + fmtNum(e.attr["humidity"].as<float>(), 0) + " %";
    if (e.attr["wind_speed"].is<float>()) s += " · " + fmtNum(e.attr["wind_speed"].as<float>(), 0) + " " + String(e.attr["wind_speed_unit"] | "km/h");
    lv_label_set_text(t->sub, s.c_str());
  });
  return t->card;
}

// ---------------- Text ----------------
static lv_obj_t *tileText(const TileCtx &c) {
  Tile *t = baseTile(c, ICO_INFO);
  lv_obj_set_style_bg_opa(t->card, c.def["hintergrund"] | false ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
  int size = c.def["groesse"] | 20;
  const lv_font_t *f = size >= 48 ? &kw_font_64 : size >= 26 ? &kw_font_28 : size >= 18 ? &kw_font_20 : &kw_font_14;
  t->value = mkLabel(t->card, f, th.text, c.def["text"] | "");
  lv_obj_set_width(t->value, c.w - 20);
  lv_label_set_long_mode(t->value, LV_LABEL_LONG_WRAP);
  String al = c.def["ausrichtung"] | "links";
  lv_obj_set_style_text_align(t->value, al == "mitte" ? LV_TEXT_ALIGN_CENTER : al == "rechts" ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_LEFT, 0);
  lv_obj_align(t->value, LV_ALIGN_LEFT_MID, 0, 0);
  // Höhe passt sich dem Text an (mindestens die Rasterhöhe)
  lv_obj_set_height(t->card, LV_SIZE_CONTENT);
  lv_obj_set_style_min_height(t->card, c.def["hoehe"].is<int>() ? c.h : 40, 0);
  return t->card;
}

// ---------------- Markdown mit Vorlagen (rendert Home Assistant) ----------------
static lv_obj_t *tileMarkdown(const TileCtx &c) {
  lv_obj_t *o = tileText(c);
  Tile *t = tiles.back();
  lv_label_set_text(t->value, "…");
  JsonDocument cmd;
  cmd["type"] = "render_template";
  cmd["template"] = c.def["vorlage"] | "";
  cmd["strict"] = false;
  cmd["report_errors"] = false;
  JsonObject vars = cmd["variables"].to<JsonObject>();
  vars["user"] = ha_user_name().length() ? ha_user_name() : cfg.panel;
  vars["panel"] = cfg.panel;
  uint32_t gen = tiles_gen;
  ha_stream(cmd, [t, gen](JsonObjectConst ev) {
    if (gen != tiles_gen) return;
    if (ev["result"].is<const char *>()) lv_label_set_text(t->value, md_plain(ev["result"].as<const char *>()).c_str());
    else if (ev["result"].is<JsonVariantConst>() && !ev["result"].isNull()) lv_label_set_text(t->value, ev["result"].as<String>().c_str());
  });
  return o;
}

// ---------------- Gauge ----------------
static lv_obj_t *tileGauge(const TileCtx &c) {
  Tile *t = baseTile(c, ICO_INFO);
  t->vmin = c.def["min"] | 0.0f;
  t->vmax = c.def["max"] | 100.0f;
  if (t->vmax <= t->vmin) t->vmax = t->vmin + 1;
  if (c.def["stufen"].is<JsonObjectConst>()) t->data.set(c.def["stufen"]);
  int d = min(c.w, c.h - 22) - 8;
  t->slider = lv_arc_create(t->card);
  lv_obj_set_size(t->slider, d, d);
  lv_arc_set_bg_angles(t->slider, 135, 45);
  lv_arc_set_range(t->slider, 0, 1000);
  lv_arc_set_value(t->slider, 0);
  lv_obj_remove_style(t->slider, nullptr, LV_PART_KNOB);
  lv_obj_remove_flag(t->slider, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_width(t->slider, d / 9, LV_PART_MAIN);
  lv_obj_set_style_arc_width(t->slider, d / 9, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(t->slider, th.cardOn, LV_PART_MAIN);
  lv_obj_set_style_arc_color(t->slider, th.accent, LV_PART_INDICATOR);
  lv_obj_align(t->slider, LV_ALIGN_TOP_MID, 0, 0);
  t->value = mkLabel(t->card, d > 120 ? &kw_font_28 : &kw_font_20, th.text, "–");
  lv_obj_align_to(t->value, t->slider, LV_ALIGN_CENTER, 0, 0);
  t->title = mkLabel(t->card, &kw_font_14, th.textDim, t->name.c_str());
  lv_label_set_long_mode(t->title, LV_LABEL_LONG_DOT);
  lv_obj_set_width(t->title, c.w - 20);
  lv_obj_set_style_text_align(t->title, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(t->title, LV_ALIGN_BOTTOM_MID, 0, 0);
  ha_watch(t->entity, [t](const String &, const Entity &e) {
    nameFromEntity(t, e);
    float v = t->attribute.length() ? e.attr[t->attribute].as<float>() : e.state.toFloat();
    bool num = e.state.length() && (isdigit(e.state[0]) || e.state[0] == '-');
    float p = (v - t->vmin) / (t->vmax - t->vmin);
    lv_arc_set_value(t->slider, num ? (int)(constrain(p, 0.0f, 1.0f) * 1000) : 0);
    // Farbstufen wie in HA: ab "red" rot, ab "yellow" gelb, ab "green" grün
    lv_color_t col = th.accent;
    JsonObjectConst sv = t->data.as<JsonObjectConst>();
    if (sv["green"].is<float>() && v >= sv["green"].as<float>()) col = th.ok;
    if (sv["yellow"].is<float>() && v >= sv["yellow"].as<float>()) col = lv_color_hex(0xFFC107);
    if (sv["red"].is<float>() && v >= sv["red"].as<float>()) col = th.warn;
    lv_obj_set_style_arc_color(t->slider, col, LV_PART_INDICATOR);
    String s = num ? fmtNum(v, fabs(v - round(v)) > 0.01) : fmt_state(&e);
    if (num) {
      String u = t->unit.length() ? t->unit : String(e.attr["unit_of_measurement"] | "");
      if (u.length()) s += " " + u;
    }
    lv_label_set_text(t->value, s.c_str());
  });
  return t->card;
}

// ---------------- Verlaufs- / Statistik-Graph ----------------
static const uint16_t GRAPH_PTS = 48;
static const uint32_t GRAPH_COL[] = {0x03A9F4, 0xFF9800, 0x4CAF50, 0xE91E63};

static lv_obj_t *tileGraph(const TileCtx &c) {
  Tile *t = baseTile(c, ICO_INFO);
  for (JsonVariantConst v : c.def["entities"].as<JsonArrayConst>())
    if (t->ents.size() < 4 && v.is<const char *>()) t->ents.push_back(v.as<const char *>());
  if (t->ents.empty() && t->entity.length()) t->ents.push_back(t->entity);
  if (!t->entity.length() && !t->ents.empty()) t->entity = t->ents[0];
  t->hours = constrain((int)(c.def["stunden"] | 24), 1, 24 * 30);
  t->stats = String(c.def["quelle"] | "") == "statistik";
  t->interval = t->stats ? 30 * 60000UL : 5 * 60000UL;
  t->title = mkLabel(t->card, &kw_font_14, th.textDim, t->name.c_str());
  lv_label_set_long_mode(t->title, LV_LABEL_LONG_DOT);
  lv_obj_set_width(t->title, c.w - 90);
  lv_obj_align(t->title, LV_ALIGN_TOP_LEFT, 0, 0);
  t->value = mkLabel(t->card, &kw_font_20, th.text, "");
  lv_obj_align(t->value, LV_ALIGN_TOP_RIGHT, 0, -3);
  t->chart = lv_chart_create(t->card);
  lv_obj_set_size(t->chart, c.w - 20, c.h - 44);
  lv_obj_align(t->chart, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_chart_set_type(t->chart, LV_CHART_TYPE_LINE);
  lv_chart_set_point_count(t->chart, GRAPH_PTS);
  lv_chart_set_div_line_count(t->chart, 3, 0);
  lv_obj_set_style_bg_opa(t->chart, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(t->chart, 0, 0);
  lv_obj_set_style_pad_all(t->chart, 2, 0);
  lv_obj_set_style_line_color(t->chart, th.cardOn, LV_PART_MAIN);
  lv_obj_set_style_size(t->chart, 0, 0, LV_PART_INDICATOR);  // keine Punkte
  lv_obj_set_style_line_width(t->chart, 2, LV_PART_ITEMS);
  lv_obj_remove_flag(t->chart, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(t->chart, LV_OBJ_FLAG_EVENT_BUBBLE);
  for (size_t i = 0; i < t->ents.size(); i++) {
    t->ser[i] = lv_chart_add_series(t->chart, lv_color_hex(GRAPH_COL[i]), LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_all_value(t->chart, t->ser[i], LV_CHART_POINT_NONE);
  }
  lv_obj_add_event_cb(t->card, [](lv_event_t *e) { ((Tile *)lv_event_get_user_data(e))->lastFetch = 0; }, LV_EVENT_CLICKED, t);
  if (t->entity.indexOf('.') > 0 && t->entity.indexOf(':') < 0)
    ha_watch(t->entity, [t](const String &, const Entity &e) {
      nameFromEntity(t, e);
      lv_label_set_text(t->value, fmt_state(&e).c_str());
    });
  return t->card;
}

static void graphFill(Tile *t, std::vector<std::vector<float>> &vals) {
  float lo = 1e30, hi = -1e30;
  for (auto &v : vals)
    for (float x : v)
      if (!isnan(x)) { lo = min(lo, x); hi = max(hi, x); }
  if (lo > hi) return;
  if (hi - lo < 0.1f) { hi += 0.5f; lo -= 0.5f; }
  float pad = (hi - lo) * 0.08f;
  lv_chart_set_range(t->chart, LV_CHART_AXIS_PRIMARY_Y, (int32_t)floorf((lo - pad) * 10), (int32_t)ceilf((hi + pad) * 10));
  for (size_t i = 0; i < vals.size() && i < 4; i++)
    for (uint16_t k = 0; k < GRAPH_PTS; k++)
      lv_chart_set_value_by_id(t->chart, t->ser[i], k, isnan(vals[i][k]) ? LV_CHART_POINT_NONE : (int32_t)lroundf(vals[i][k] * 10));
  lv_chart_refresh(t->chart);
}

static void graphFetch(Tile *t) {
  time_t now = time(nullptr);
  if (now < 1600000000 || t->ents.empty() || t->busy) return;  // Uhrzeit noch nicht gestellt
  time_t start = now - (time_t)t->hours * 3600;
  char iso[32];
  strftime(iso, sizeof iso, "%Y-%m-%dT%H:%M:%SZ", gmtime(&start));
  JsonDocument cmd;
  if (t->stats) {
    cmd["type"] = "recorder/statistics_during_period";
    cmd["period"] = t->hours > 72 ? "day" : "hour";
    JsonArray ty = cmd["types"].to<JsonArray>();
    ty.add("mean");
    ty.add("state");
    ty.add("sum");
    JsonArray ids = cmd["statistic_ids"].to<JsonArray>();
    for (auto &e : t->ents) ids.add(e);
  } else {
    cmd["type"] = "history/history_during_period";
    cmd["minimal_response"] = true;
    cmd["no_attributes"] = true;
    cmd["significant_changes_only"] = false;
    JsonArray ids = cmd["entity_ids"].to<JsonArray>();
    for (auto &e : t->ents) ids.add(e);
  }
  cmd["start_time"] = iso;
  t->busy = true;
  uint32_t gen = tiles_gen;
  ha_request(cmd, [t, gen, start, now](bool ok, JsonVariantConst res) {
    if (gen != tiles_gen) return;
    t->busy = false;
    if (!ok) return;
    double span = (double)(now - start);
    std::vector<std::vector<float>> vals(t->ents.size(), std::vector<float>(GRAPH_PTS, NAN));
    for (size_t i = 0; i < t->ents.size(); i++) {
      JsonArrayConst arr = res[t->ents[i]];
      float last = NAN;
      int k = 0;
      for (JsonVariantConst p : arr) {
        double ts;
        float v;
        if (t->stats) {
          ts = (p["start"] | 0.0) / 1000.0;
          v = p["mean"].is<float>() ? p["mean"].as<float>() : p["state"].is<float>() ? p["state"].as<float>() : p["sum"] | NAN;
        } else {
          ts = p["lu"].is<double>() ? p["lu"].as<double>() : (p["lc"] | 0.0);
          const char *st = p["s"] | "";
          v = (*st && (isdigit(st[0]) || st[0] == '-')) ? atof(st) : NAN;
        }
        // Stufenkurve: jeder Messpunkt gilt bis zum nächsten
        int idx = (int)((ts - start) / span * (GRAPH_PTS - 1));
        idx = constrain(idx, 0, GRAPH_PTS - 1);
        while (k < idx) vals[i][k++] = last;
        last = v;
      }
      while (k < GRAPH_PTS) vals[i][k++] = last;
    }
    graphFill(t, vals);
  });
}

// ---------------- Bedingungen (Bedingt-Karte, Sichtbarkeit) ----------------
static bool condOk(JsonObjectConst c) {
  String ent = c["entity"] | "";
  if (!ent.length()) return true;  // Bildschirm-, Benutzer- usw. Bedingungen gelten auf dem Panel immer
  const Entity *e = ha_get(ent);
  String st = e ? e->state : "unavailable";
  auto match = [&](JsonVariantConst v) {
    if (v.is<JsonArrayConst>()) {
      for (JsonVariantConst x : v.as<JsonArrayConst>())
        if (st == x.as<String>()) return true;
      return false;
    }
    return st == v.as<String>();
  };
  if (!c["state"].isNull() && !match(c["state"])) return false;
  if (!c["state_not"].isNull() && match(c["state_not"])) return false;
  if (!c["above"].isNull() || !c["below"].isNull()) {
    if (!st.length() || !(isdigit(st[0]) || st[0] == '-')) return false;
    float v = st.toFloat();
    if (!c["above"].isNull() && !(v > c["above"].as<float>())) return false;
    if (!c["below"].isNull() && !(v < c["below"].as<float>())) return false;
  }
  return true;
}

static void watchConditions(lv_obj_t *card, JsonArrayConst conds) {
  auto doc = std::make_shared<JsonDocument>();
  doc->set(conds);
  auto eval = [card, doc](const String &, const Entity &) {
    bool ok = true;
    for (JsonObjectConst c : doc->as<JsonArrayConst>()) ok = ok && condOk(c);
    if (ok) lv_obj_remove_flag(card, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(card, LV_OBJ_FLAG_HIDDEN);
  };
  lv_obj_add_flag(card, LV_OBJ_FLAG_HIDDEN);
  bool any = false;
  for (JsonObjectConst c : conds) {
    String ent = c["entity"] | "";
    if (ent.length()) { ha_watch(ent, eval); any = true; }
  }
  if (!any) lv_obj_remove_flag(card, LV_OBJ_FLAG_HIDDEN);
}

// ---------------- Fabrik ----------------
lv_obj_t *tile_create(const TileCtx &c) {
  String typ = c.def["typ"] | "";
  if (typ.startsWith("d_")) return dtile_create(c);  // Designer-Element
  String ent = c.def["entity"] | "";
  String dom = domainOf(ent);
  if (!typ.length()) {  // Typ aus Entity ableiten
    if (dom == "light") typ = "licht";
    else if (dom == "sensor" || dom == "binary_sensor" || dom == "input_number" || dom == "person" || dom == "device_tracker") typ = "sensor";
    else if (dom == "climate") typ = "thermostat";
    else if (dom == "cover") typ = "rollo";
    else if (dom == "scene" || dom == "script" || dom == "button" || dom == "input_button") typ = "szene";
    else if (dom == "media_player") typ = "media";
    else if (dom == "camera" || dom == "image") typ = "kamera";
    else if (dom == "todo" || dom == "calendar" || dom == "event" || dom == "update" || dom == "zone" || dom == "sun") typ = "sensor";
    else if (dom == "alarm_control_panel") typ = "alarm";
    else if (dom == "weather") typ = "wetter";
    else typ = "schalter";
  }
  lv_obj_t *o = nullptr;
  if (typ == "licht") o = tileSwitch(c, true);
  else if (typ == "schalter") o = tileSwitch(c, false);
  else if (typ == "sensor" || typ == "wert") o = tileSensor(c);
  else if (typ == "thermostat") o = tileClimate(c);
  else if (typ == "rollo") o = tileCover(c);
  else if (typ == "media") o = tileMedia(c);
  else if (typ == "kamera") o = tileCamera(c);
  else if (typ == "alarm") o = tileAlarm(c);
  else if (typ == "uhr") o = tileClock(c);
  else if (typ == "wetter") o = tileWeather(c);
  else if (typ == "text") o = tileText(c);
  else if (typ == "szene" || typ == "taste" || typ == "seite") o = tileAction(c);
  else if (typ == "markdown") o = tileMarkdown(c);
  else if (typ == "gauge") o = tileGauge(c);
  else if (typ == "graph") o = tileGraph(c);
  else if (typ == "bild") o = tileCamera(c);
  else if (typ == "grundriss") o = tileFloor(c);
  else if (typ == "neonplan") return neonplan_create(c);
  if (o) {
    tiles.back()->type = (typ == "bild" || typ == "grundriss") ? "kamera" : typ;
    if (c.def["bedingungen"].is<JsonArrayConst>()) watchConditions(o, c.def["bedingungen"]);
    return o;
  }
  // Unbekannt
  Tile *t = baseTile(c, ICO_WARN);
  addIconName(t, true);
  lv_label_set_text_fmt(t->value, "Typ \"%s\"?", typ.c_str());
  return t->card;
}

void tiles_reset() {
  closeDlg();
  dtiles_reset();
  neonplan_reset();
  tiles_gen++;
  for (Tile *t : tiles) {
    if (t->pix) heap_caps_free(t->pix);
    delete t;
  }
  tiles.clear();
}

void tiles_loop() {
  dtiles_loop();
  neonplan_loop();
  static uint32_t lastClock = 0;
  uint32_t now = millis();
  bool tick = now - lastClock > 1000;
  if (tick) lastClock = now;
  for (Tile *t : tiles) {
    if (t->type == "uhr" && tick) clockUpdate(t);
    if (t->type == "graph" && !t->busy && !ui_saver_active() && (now - t->lastFetch > t->interval || !t->lastFetch) && tabActive(t) && ha_ok()) {
      t->lastFetch = now ? now : 1;
      graphFetch(t);
      return;
    }
    if (t->type == "kamera" && t->img && !ui_saver_active() && (now - t->lastFetch > t->interval || !t->lastFetch) && tabActive(t)) {
      t->lastFetch = now ? now : 1;
      cameraFetch(t);
      return;  // höchstens ein Bild pro Durchlauf
    }
  }
}
