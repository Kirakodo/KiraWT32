// Layout: JSON aus Home Assistant laden (/local/kirawt32/<panel>.json) und mit LVGL aufbauen
#include "kw.h"
#include "psram_alloc.h"

static JsonDocument doc(SpiRamAllocator::instance());
static bool loaded = false;
static String err;
static uint32_t lastHash = 0;
static uint32_t lastPoll = 0;
static bool reloadReq = true;
static lv_obj_t *tv = nullptr;
static String pin;
static uint32_t lockAfter = 0, homeAfter = 0;
static bool wentHome = false;
static std::vector<String> titles;
static bool requesting = false;
static bool eventsHooked = false;

static uint32_t fnv(const String &s) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < s.length(); i++) h = (h ^ (uint8_t)s[i]) * 16777619u;
  return h;
}

String layout_error() { return err; }
bool layout_loaded() { return loaded; }
const String &layout_pin() { return pin; }
uint32_t layout_lock_after_s() { return lockAfter; }
int layout_page_count() { return titles.size(); }

static String layoutPath() {
  String p = cfg.layoutPath;
  p.replace("{panel}", cfg.panel);
  return p;
}

void layout_set_page(int idx) {
  if (!tv || idx < 0 || idx >= (int)titles.size()) return;
  lv_tabview_set_active(tv, idx, LV_ANIM_ON);
  ui_set_title(titles[idx]);
}

int ui_current_page() { return tv ? (int)lv_tabview_get_tab_active(tv) : 0; }

static void onTab(lv_event_t *e) {
  uint32_t i = lv_tabview_get_tab_active(tv);
  if (i < titles.size()) ui_set_title(titles[i]);
  mqtt_publish_state();
}

void layout_rebuild() {
  if (!loaded) return;
  ha_clear_watches();
  mqtt_clear_subs();
  gpio_clear_watches();
  tiles_reset();
  JsonObjectConst L0 = doc.as<JsonObjectConst>();
  ui_show_header(L0["kopfzeile"] | true);
  lv_obj_t *root = ui_root();
  lv_obj_clean(root);
  tv = nullptr;
  titles.clear();

  JsonObjectConst L = doc.as<JsonObjectConst>();
  // Einstellungen aus dem Konfigurator; eine Layout-Datei darf sie überschreiben
  pin = L["sperre"]["pin"].is<int>() ? String(L["sperre"]["pin"].as<int>()) : String(L["sperre"]["pin"] | cfg.pin.c_str());
  lockAfter = L["sperre"]["nach_sekunden"] | (int)cfg.lockSec;
  homeAfter = L["startseite_nach"] | (int)cfg.homeSec;

  int W = lv_obj_get_width(root);
  String nav = L["navigation"] | cfg.nav.c_str();
  bool tabs = nav != "wischen" && !(nav == "auto" && L["seiten"].size() <= 1);
  if (L["frei"] | false) tabs = tabs && L["seiten"].size() > 1;

  tv = lv_tabview_create(root);
  lv_obj_set_size(tv, LV_PCT(100), LV_PCT(100));
  lv_obj_set_style_bg_color(tv, th.bg, 0);
  lv_obj_set_style_bg_opa(tv, LV_OPA_COVER, 0);
  lv_tabview_set_tab_bar_position(tv, LV_DIR_BOTTOM);
  lv_tabview_set_tab_bar_size(tv, tabs ? 46 : 0);
  lv_obj_t *bar = lv_tabview_get_tab_bar(tv);
  lv_obj_set_style_bg_color(bar, th.card, 0);
  lv_obj_set_style_text_color(bar, th.textDim, 0);
  lv_obj_set_style_text_font(bar, &kw_font_14, 0);
  if (!tabs) lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_event_cb(tv, onTab, LV_EVENT_VALUE_CHANGED, nullptr);

  int defCols = cfg.cols ? cfg.cols : (W >= 440 ? 3 : 2);
  JsonArrayConst pages = L["seiten"];
  for (JsonObjectConst P : pages) {
    String title = P["titel"] | "Seite";
    titles.push_back(title);
    lv_obj_t *tab = lv_tabview_add_tab(tv, title.c_str());
    lv_obj_set_style_bg_color(tab, th.bg, 0);
    lv_obj_set_style_bg_opa(tab, LV_OPA_COVER, 0);
    if (P["hintergrund"].is<const char *>()) lv_obj_set_style_bg_color(tab, lv_color_hex(strtoul((P["hintergrund"] | "#000000") + 1, nullptr, 16)), 0);
    if (P["frei"] | (L["frei"] | false)) {  // Designer: Elemente mit Pixel-Position
      lv_obj_set_style_pad_all(tab, 0, 0);
      lv_obj_set_scroll_dir(tab, LV_DIR_NONE);
      lv_obj_remove_flag(tab, LV_OBJ_FLAG_SCROLLABLE);
      for (JsonObjectConst el : P["elemente"].as<JsonArrayConst>()) {
        TileCtx c{el, tab, max(8, (int)(el["b"] | 80)), max(8, (int)(el["h"] | 40))};
        lv_obj_t *o = tile_create(c);
        if (o) lv_obj_set_pos(o, el["x"] | 0, el["y"] | 0);
      }
      continue;
    }
    const int pad = 8, gap = 8;
    lv_obj_set_style_pad_all(tab, pad, 0);
    lv_obj_set_style_pad_row(tab, gap, 0);
    lv_obj_set_style_pad_column(tab, gap, 0);
    lv_obj_set_flex_flow(tab, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_scroll_dir(tab, LV_DIR_VER);
    int cols = P["spalten"] | (L["spalten"] | defCols);
    cols = constrain(cols, 1, 6);
    int rowH = P["zeilenhoehe"] | (L["zeilenhoehe"] | 96);
    int unitW = (W - 2 * pad - (cols - 1) * gap) / cols;
    for (JsonObjectConst el : P["elemente"].as<JsonArrayConst>()) {
      int span = constrain((int)(el["breite"] | 1), 1, cols);
      int rows = constrain((int)(el["hoehe"] | 1), 1, 8);
      TileCtx c{el, tab, span * unitW + (span - 1) * gap, rows * rowH + (rows - 1) * gap};
      tile_create(c);
    }
  }
  if (titles.empty()) {
    err = "Das Layout enthält keine Seiten (\"seiten\": [...]).";
    return;
  }
  ui_set_title(titles[0]);
  ha_resubscribe();
}

static void apply(const String &newErr, uint32_t h) {
  if (newErr.length()) {
    err = newErr;
    if (loaded) {  // altes Layout bleibt stehen, Fehler nur im Protokoll
      Serial.println("Layout: " + newErr);
      err = "";
    }
    return;
  }
  if (loaded && h == lastHash) return;
  lastHash = h;
  err = "";
  loaded = true;
  layout_rebuild();
}

static String dashboardPath() {
  return cfg.dashboard.length() ? cfg.dashboard : cfg.panel;
}

static void loadDashboard() {
  if (!ha_ok() || requesting) return;
  requesting = true;
  JsonDocument cmd;
  cmd["type"] = "lovelace/config";
  String dp = dashboardPath();
  if (dp == "lovelace") cmd["url_path"] = nullptr;
  else cmd["url_path"] = dp;
  ha_request(cmd, [dp](bool ok, JsonVariantConst res) {
    requesting = false;
    if (!ok) {
      String code = res["code"] | "";
      String msg = res["message"] | "";
      if (code == "config_not_found" || msg.indexOf("not found") >= 0 || msg.indexOf("Unknown") >= 0)
        apply("Dashboard „" + dp + "“ nicht gefunden oder noch leer.\nIn HA unter Einstellungen → Dashboards ein Dashboard\nmit der Adresse /" + dp + " anlegen und eine Karte hinzufügen.", 0);
      else
        apply("Dashboard konnte nicht geladen werden:\n" + msg, 0);
      return;
    }
    String raw;
    serializeJson(res, raw);
    uint32_t h = fnv(raw);
    if (loaded && h == lastHash) return;
    String e;
    JsonDocument tmp(SpiRamAllocator::instance());
    if (!lovelace_convert(res, tmp, e)) { apply(e, 0); return; }
    doc = tmp;
    Serial.printf("Dashboard /%s geladen (%u Bytes)\n", dp.c_str(), raw.length());
    apply("", h);
  });
}

// Standard-Betrieb: Layout aus dem Designer im Panel-Speicher
static void loadLocal() {
  String body;
  if (!fs_read("/layout.json", body)) {
    loaded = false;
    err = fs_ok() ? "Noch kein Layout.\nIm Designer auf devsven.de/Key/WT32\ngestalten und per USB übertragen." : "Panel-Speicher nicht verfügbar.";
    if (!fs_ok()) return;
    tiles_reset();
    lv_obj_clean(ui_root());
    tv = nullptr;
    return;
  }
  uint32_t h = fnv(body);
  if (loaded && h == lastHash) return;
  DeserializationError de = deserializeJson(doc, body);
  if (de) {
    err = String("Fehler im Layout:\n") + de.c_str();
    loaded = false;
    return;
  }
  lastHash = h;
  err = "";
  loaded = true;
  Serial.printf("Designer-Layout geladen (%u Bytes)\n", body.length());
  layout_rebuild();
}

static void load() {
  if (kw_standard()) { loadLocal(); return; }
  if (cfg.source != "datei") { loadDashboard(); return; }
  String body;
  int status = 0;
  String path = layoutPath();
  if (!ha_http_get(path, &body, nullptr, nullptr, &status)) {
    if (!loaded) {
      if (status == 404)
        err = "Layout-Datei fehlt.\nLege in HA die Datei an:\n/config/www/kirawt32/" + cfg.panel + ".json";
      else if (status > 0)
        err = "Layout konnte nicht geladen werden (HTTP " + String(status) + ").";
      else
        err = "";
    }
    return;
  }
  uint32_t h = fnv(body);
  if (loaded && h == lastHash) return;
  DeserializationError de = deserializeJson(doc, body);
  if (de) {
    err = String("Fehler im Layout-JSON:\n") + de.c_str();
    loaded = false;
    lastHash = h;
    return;
  }
  lastHash = h;
  err = "";
  loaded = true;
  Serial.printf("Layout geladen (%u Bytes)\n", body.length());
  layout_rebuild();
}

void layout_reload(bool force) {
  if (force) lastHash = 0;
  reloadReq = true;
}

void layout_init() {
  // Änderungen am Dashboard in HA -> sofort neu laden
  ha_on_event("lovelace_updated", [](JsonObjectConst d) {
    if (cfg.source == "datei") return;
    String up = d["url_path"].isNull() ? String("lovelace") : String(d["url_path"] | "");
    if (up == dashboardPath()) layout_reload(false);
  });
}

void layout_loop() {
  uint32_t now = millis();
  if (kw_standard()) {
    if (reloadReq) {
      reloadReq = false;
      load();
    }
  } else if (!net_ok() || !cfg.haUrl.length()) {
    return;
  } else {
  // Dashboard: nach jeder (Neu-)Verbindung einmal laden, danach nur bei lovelace_updated
  static bool wasOk = false;
  if (cfg.source != "datei") {
    if (ha_ok() && !wasOk) reloadReq = true;
    wasOk = ha_ok();
    if (reloadReq && ha_ok()) {
      reloadReq = false;
      load();
    }
  } else if (reloadReq || now - lastPoll > 30000) {
    reloadReq = false;
    lastPoll = now;
    load();
  }
  }
  // Nach Inaktivität zurück zur ersten Seite
  if (tv && homeAfter > 0) {
    if (board_idle_ms() > homeAfter * 1000UL) {
      if (!wentHome && lv_tabview_get_tab_active(tv) != 0) layout_set_page(0);
      wentHome = true;
    } else {
      wentHome = false;
    }
  }
}
