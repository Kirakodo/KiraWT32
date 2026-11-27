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

static void onTab(lv_event_t *e) {
  uint32_t i = lv_tabview_get_tab_active(tv);
  if (i < titles.size()) ui_set_title(titles[i]);
}

void layout_rebuild() {
  if (!loaded) return;
  ha_clear_watches();
  tiles_reset();
  lv_obj_t *root = ui_root();
  lv_obj_clean(root);
  tv = nullptr;
  titles.clear();

  JsonObjectConst L = doc.as<JsonObjectConst>();
  pin = L["sperre"]["pin"].is<int>() ? String(L["sperre"]["pin"].as<int>()) : String(L["sperre"]["pin"] | "");
  lockAfter = L["sperre"]["nach_sekunden"] | 0;
  homeAfter = L["startseite_nach"] | 0;

  int W = lv_obj_get_width(root);
  String nav = L["navigation"] | "tabs";
  bool tabs = nav != "wischen";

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

  int defCols = W >= 440 ? 3 : 2;
  JsonArrayConst pages = L["seiten"];
  for (JsonObjectConst P : pages) {
    String title = P["titel"] | "Seite";
    titles.push_back(title);
    lv_obj_t *tab = lv_tabview_add_tab(tv, title.c_str());
    lv_obj_set_style_bg_color(tab, th.bg, 0);
    lv_obj_set_style_bg_opa(tab, LV_OPA_COVER, 0);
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

static void load() {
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

void layout_init() {}

void layout_loop() {
  if (!net_ok() || !cfg.haUrl.length()) return;
  uint32_t now = millis();
  if (reloadReq || now - lastPoll > 30000) {
    reloadReq = false;
    lastPoll = now;
    load();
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
