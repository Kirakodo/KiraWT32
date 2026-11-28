// Grundoberfläche: Kopfzeile, Hinweise, Popups, PIN-Sperre, Bildschirmschoner, Helligkeit, Theme
#include "kw.h"
#include <time.h>

Theme th;
static lv_obj_t *header, *lblTitle, *lblClock, *lblStatus, *body;
static lv_obj_t *msgBox = nullptr, *msgIcon, *msgTitle, *msgText;
static lv_obj_t *popup = nullptr;
static lv_timer_t *popupTimer = nullptr;
static lv_obj_t *lockScr = nullptr, *lockDots;
static String lockInput;
static lv_obj_t *saverScr = nullptr, *saverTime, *saverDate;
static bool saverOn = false, locked = false;
static bool darkActive = true;
static uint32_t lastSec = 0;
static const int HEADER_H = 32;

static const char *WOCHENTAG[] = {"Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"};
static const char *MONAT[] = {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober", "November", "Dezember"};

static void setTheme(bool dark) {
  darkActive = dark;
  th.dark = dark;
  if (dark) {
    th.bg = lv_color_hex(0x0F1115);
    th.card = lv_color_hex(0x1C2029);
    th.cardOn = lv_color_hex(0x3A3020);
    th.text = lv_color_hex(0xE8EAED);
    th.textDim = lv_color_hex(0x8A919C);
    th.accent = lv_color_hex(0xF5A623);
  } else {
    th.bg = lv_color_hex(0xE9ECF1);
    th.card = lv_color_hex(0xFFFFFF);
    th.cardOn = lv_color_hex(0xFFF1D6);
    th.text = lv_color_hex(0x1D2127);
    th.textDim = lv_color_hex(0x687080);
    th.accent = lv_color_hex(0xE08A00);
  }
  th.warn = lv_color_hex(0xE5484D);
  th.ok = lv_color_hex(0x30A46C);
  lv_theme_t *t = lv_theme_default_init(lv_display_get_default(), th.accent, lv_color_hex(0x3E8EED), dark, &kw_font_14);
  lv_display_set_theme(lv_display_get_default(), t);
}

static bool wantDark() {
  if (cfg.theme == "hell") return false;
  if (cfg.theme == "dunkel") return true;
  const Entity *sun = ha_get("sun.sun");
  if (sun && sun->valid) return sun->state == "below_horizon";
  struct tm tm;
  if (time_ok() && getLocalTime(&tm, 0)) return tm.tm_hour < 7 || tm.tm_hour >= 20;
  return true;
}

static void styleBase() {
  lv_obj_t *scr = lv_screen_active();
  lv_obj_set_style_bg_color(scr, th.bg, 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(header, th.bg, 0);
  lv_obj_set_style_text_color(lblTitle, th.text, 0);
  lv_obj_set_style_text_color(lblClock, th.text, 0);
}

void ui_show_header(bool on) {
  int w = board_width(), h = board_height();
  if (on) lv_obj_remove_flag(header, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(header, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_size(body, w, on ? h - HEADER_H : h);
  lv_obj_set_pos(body, 0, on ? HEADER_H : 0);
  lv_obj_update_layout(body);
}

lv_obj_t *ui_root() { return body; }
void ui_set_title(const String &t) { lv_label_set_text(lblTitle, t.c_str()); }

void ui_init() {
  setTheme(true);
  lv_obj_t *scr = lv_screen_active();
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  int w = board_width(), h = board_height();

  header = lv_obj_create(scr);
  lv_obj_remove_style_all(header);
  lv_obj_set_size(header, w, HEADER_H);
  lv_obj_set_style_bg_opa(header, LV_OPA_COVER, 0);
  lv_obj_set_style_pad_hor(header, 10, 0);
  lblTitle = lv_label_create(header);
  lv_obj_set_style_text_font(lblTitle, &kw_font_20, 0);
  lv_label_set_long_mode(lblTitle, LV_LABEL_LONG_DOT);
  lv_obj_set_width(lblTitle, w - 130);
  lv_obj_align(lblTitle, LV_ALIGN_LEFT_MID, 0, 0);
  lv_label_set_text(lblTitle, "KiraWT32");
  lblClock = lv_label_create(header);
  lv_obj_set_style_text_font(lblClock, &kw_font_20, 0);
  lv_obj_align(lblClock, LV_ALIGN_RIGHT_MID, 0, 0);
  lv_label_set_text(lblClock, "--:--");
  lblStatus = lv_label_create(header);
  lv_obj_set_style_text_font(lblStatus, &kw_font_14, 0);
  lv_obj_align(lblStatus, LV_ALIGN_RIGHT_MID, -62, 0);
  lv_label_set_text(lblStatus, "");

  body = lv_obj_create(scr);
  lv_obj_remove_style_all(body);
  lv_obj_set_size(body, w, h - HEADER_H);
  lv_obj_set_pos(body, 0, HEADER_H);
  lv_obj_remove_flag(body, LV_OBJ_FLAG_SCROLLABLE);

  styleBase();
}

// ---------- Vollbild-Hinweis (Einrichtung, Verbindungsprobleme) ----------
void ui_message(const char *icon, const String &title, const String &text) {
  if (!msgBox) {
    msgBox = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(msgBox);
    lv_obj_set_size(msgBox, board_width(), board_height() - HEADER_H);
    lv_obj_set_pos(msgBox, 0, HEADER_H);
    lv_obj_set_style_bg_opa(msgBox, LV_OPA_COVER, 0);
    lv_obj_set_flex_flow(msgBox, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(msgBox, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(msgBox, 20, 0);
    lv_obj_set_style_pad_row(msgBox, 14, 0);
    msgIcon = lv_label_create(msgBox);
    lv_obj_set_style_text_font(msgIcon, &kw_font_28, 0);
    msgTitle = lv_label_create(msgBox);
    lv_obj_set_style_text_font(msgTitle, &kw_font_20, 0);
    lv_obj_set_width(msgTitle, LV_PCT(100));
    lv_obj_set_style_text_align(msgTitle, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(msgTitle, LV_LABEL_LONG_WRAP);
    msgText = lv_label_create(msgBox);
    lv_obj_set_width(msgText, LV_PCT(100));
    lv_obj_set_style_text_align(msgText, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(msgText, LV_LABEL_LONG_WRAP);
  }
  lv_obj_set_style_bg_color(msgBox, th.bg, 0);
  lv_obj_set_style_text_color(msgIcon, th.accent, 0);
  lv_obj_set_style_text_color(msgTitle, th.text, 0);
  lv_obj_set_style_text_color(msgText, th.textDim, 0);
  if (strcmp(lv_label_get_text(msgTitle), title.c_str())) lv_label_set_text(msgTitle, title.c_str());
  if (strcmp(lv_label_get_text(msgText), text.c_str())) lv_label_set_text(msgText, text.c_str());
  lv_label_set_text(msgIcon, icon);
  lv_obj_remove_flag(msgBox, LV_OBJ_FLAG_HIDDEN);
}

void ui_clear_message() {
  if (msgBox) lv_obj_add_flag(msgBox, LV_OBJ_FLAG_HIDDEN);
}

// ---------- Popup aus HA ----------
static void closePopup() {
  if (popupTimer) { lv_timer_delete(popupTimer); popupTimer = nullptr; }
  if (popup) { lv_obj_delete(popup); popup = nullptr; }
}

void ui_popup(const String &title, const String &text, uint32_t seconds) {
  closePopup();
  ui_wake();
  popup = lv_obj_create(lv_layer_top());
  lv_obj_set_size(popup, LV_PCT(100), LV_PCT(100));
  lv_obj_set_style_bg_color(popup, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(popup, LV_OPA_60, 0);
  lv_obj_set_style_border_width(popup, 0, 0);
  lv_obj_set_style_radius(popup, 0, 0);
  lv_obj_t *card = lv_obj_create(popup);
  lv_obj_set_width(card, LV_PCT(88));
  lv_obj_set_height(card, LV_SIZE_CONTENT);
  lv_obj_center(card);
  lv_obj_set_style_bg_color(card, th.card, 0);
  lv_obj_set_style_border_color(card, th.accent, 0);
  lv_obj_set_style_border_width(card, 2, 0);
  lv_obj_set_style_radius(card, 16, 0);
  lv_obj_set_style_pad_all(card, 16, 0);
  lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(card, 10, 0);
  lv_obj_t *t = lv_label_create(card);
  lv_obj_set_style_text_font(t, &kw_font_20, 0);
  lv_obj_set_style_text_color(t, th.text, 0);
  lv_obj_set_width(t, LV_PCT(100));
  lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
  lv_label_set_text_fmt(t, ICO_BELL "  %s", title.length() ? title.c_str() : "Hinweis");
  lv_obj_t *x = lv_label_create(card);
  lv_obj_set_style_text_color(x, th.text, 0);
  lv_obj_set_width(x, LV_PCT(100));
  lv_label_set_long_mode(x, LV_LABEL_LONG_WRAP);
  lv_label_set_text(x, text.c_str());
  lv_obj_t *b = lv_button_create(card);
  lv_obj_set_width(b, LV_PCT(100));
  lv_obj_t *bl = lv_label_create(b);
  lv_label_set_text(bl, "OK");
  lv_obj_center(bl);
  lv_obj_add_event_cb(b, [](lv_event_t *) { closePopup(); }, LV_EVENT_CLICKED, nullptr);
  if (seconds > 0) popupTimer = lv_timer_create([](lv_timer_t *) { closePopup(); }, seconds * 1000, nullptr);
  if (popupTimer) lv_timer_set_repeat_count(popupTimer, 1);
}

// ---------- PIN-Sperre ----------
static void updateDots() {
  String s;
  for (size_t i = 0; i < lockInput.length(); i++) s += "\xE2\x80\xA2 ";  // •
  if (!s.length()) s = "PIN eingeben";
  lv_label_set_text(lockDots, s.c_str());
}

static const char *pinMap[] = {"1", "2", "3", "\n", "4", "5", "6", "\n", "7", "8", "9", "\n", ICO_BACKSPACE, "0", ICO_OK, ""};

static void pinEvent(lv_event_t *e) {
  lv_obj_t *m = (lv_obj_t *)lv_event_get_target(e);
  uint32_t id = lv_buttonmatrix_get_selected_button(m);
  const char *txt = lv_buttonmatrix_get_button_text(m, id);
  if (!txt) return;
  if (!strcmp(txt, ICO_BACKSPACE)) {
    if (lockInput.length()) lockInput.remove(lockInput.length() - 1);
  } else if (!strcmp(txt, ICO_OK)) {
    if (lockInput == layout_pin()) {
      locked = false;
      lv_obj_delete(lockScr);
      lockScr = nullptr;
      lockInput = "";
      return;
    }
    lockInput = "";
    lv_label_set_text(lockDots, "Falsche PIN");
    return;
  } else if (lockInput.length() < 12) {
    lockInput += txt;
  }
  updateDots();
}

void ui_lock() {
  if (!layout_pin().length() || locked) return;
  locked = true;
  lockInput = "";
  lockScr = lv_obj_create(lv_layer_top());
  lv_obj_set_size(lockScr, LV_PCT(100), LV_PCT(100));
  lv_obj_set_style_radius(lockScr, 0, 0);
  lv_obj_set_style_border_width(lockScr, 0, 0);
  lv_obj_set_style_bg_color(lockScr, th.bg, 0);
  lv_obj_set_style_bg_opa(lockScr, LV_OPA_COVER, 0);
  lv_obj_set_flex_flow(lockScr, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(lockScr, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(lockScr, 12, 0);
  lv_obj_t *ic = lv_label_create(lockScr);
  lv_obj_set_style_text_font(ic, &kw_font_28, 0);
  lv_obj_set_style_text_color(ic, th.accent, 0);
  lv_label_set_text(ic, ICO_LOCK);
  lockDots = lv_label_create(lockScr);
  lv_obj_set_style_text_font(lockDots, &kw_font_20, 0);
  lv_obj_set_style_text_color(lockDots, th.text, 0);
  updateDots();
  lv_obj_t *m = lv_buttonmatrix_create(lockScr);
  lv_buttonmatrix_set_map(m, pinMap);
  lv_obj_set_size(m, LV_MIN(board_width() - 20, 300), LV_MIN(board_height() - 120, 300));
  lv_obj_set_style_text_font(m, &kw_font_28, 0);
  lv_obj_add_event_cb(m, pinEvent, LV_EVENT_VALUE_CHANGED, nullptr);
}

bool ui_locked() { return locked; }

// ---------- Bildschirmschoner ----------
bool ui_saver_active() { return saverOn; }
bool ui_display_on() { return !saverOn; }
uint8_t ui_brightness() { return cfg.bright; }

// Springendes Haus (wie das DVD-Logo): prallt an den Rändern ab und wechselt dabei die Farbe
static lv_obj_t *dvd = nullptr;
static lv_timer_t *dvdTimer = nullptr;
static int dvdX = 20, dvdY = 30, dvdDx = 2, dvdDy = 2, dvdCol = 0;
static lv_obj_t *dvdParts[4];
static lv_point_precise_t roofPts[3] = {{4, 46}, {60, 6}, {116, 46}};
static const uint32_t DVD_COLS[] = {0xF5A623, 0x03A9F4, 0x4CAF50, 0xE91E63, 0x9C27B0, 0xFFEB3B, 0x00BCD4, 0xFF5722};
static const int DVD_W = 120, DVD_H = 124;

static void dvdColor() {
  lv_color_t c = lv_color_hex(DVD_COLS[dvdCol]);
  lv_obj_set_style_line_color(dvdParts[0], c, 0);
  lv_obj_set_style_border_color(dvdParts[1], c, 0);
  lv_obj_set_style_bg_color(dvdParts[2], c, 0);
  lv_obj_set_style_text_color(dvdParts[3], c, 0);
}

static void dvdStep(lv_timer_t *) {
  if (!dvd) return;
  int W = lv_obj_get_width(saverScr), H = lv_obj_get_height(saverScr);
  bool hit = false;
  dvdX += dvdDx;
  dvdY += dvdDy;
  if (dvdX <= 0) { dvdX = 0; dvdDx = -dvdDx; hit = true; }
  if (dvdX >= W - DVD_W) { dvdX = W - DVD_W; dvdDx = -dvdDx; hit = true; }
  if (dvdY <= 0) { dvdY = 0; dvdDy = -dvdDy; hit = true; }
  if (dvdY >= H - DVD_H) { dvdY = H - DVD_H; dvdDy = -dvdDy; hit = true; }
  if (hit) {
    dvdCol = (dvdCol + 1 + esp_random() % 3) % (sizeof(DVD_COLS) / sizeof(DVD_COLS[0]));
    dvdColor();
  }
  lv_obj_set_pos(dvd, dvdX, dvdY);
}

static void dvdCreate() {
  dvd = lv_obj_create(saverScr);
  lv_obj_remove_style_all(dvd);
  lv_obj_set_size(dvd, DVD_W, DVD_H);
  lv_obj_remove_flag(dvd, LV_OBJ_FLAG_CLICKABLE);
  dvdParts[0] = lv_line_create(dvd);  // Dach
  lv_line_set_points(dvdParts[0], roofPts, 3);
  lv_obj_set_style_line_width(dvdParts[0], 8, 0);
  lv_obj_set_style_line_rounded(dvdParts[0], true, 0);
  dvdParts[1] = lv_obj_create(dvd);  // Hauswand
  lv_obj_remove_style_all(dvdParts[1]);
  lv_obj_set_style_border_width(dvdParts[1], 7, 0);
  lv_obj_set_style_border_side(dvdParts[1], (lv_border_side_t)(LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_RIGHT | LV_BORDER_SIDE_BOTTOM), 0);
  lv_obj_set_size(dvdParts[1], 84, 48);
  lv_obj_set_pos(dvdParts[1], 18, 38);
  dvdParts[2] = lv_obj_create(dvd);  // Tür
  lv_obj_remove_style_all(dvdParts[2]);
  lv_obj_set_style_bg_opa(dvdParts[2], LV_OPA_COVER, 0);
  lv_obj_set_style_radius(dvdParts[2], 3, 0);
  lv_obj_set_size(dvdParts[2], 20, 28);
  lv_obj_set_pos(dvdParts[2], 50, 58);
  dvdParts[3] = lv_label_create(dvd);  // Schriftzug
  lv_obj_set_style_text_font(dvdParts[3], &kw_font_28, 0);
  lv_label_set_text(dvdParts[3], "HOME");
  lv_obj_align(dvdParts[3], LV_ALIGN_BOTTOM_MID, 0, 0);
  int W = lv_obj_get_width(lv_layer_top()), H = lv_obj_get_height(lv_layer_top());
  dvdX = esp_random() % max(1, W - DVD_W);
  dvdY = esp_random() % max(1, H - DVD_H);
  dvdDx = (esp_random() & 1) ? 2 : -2;
  dvdDy = (esp_random() & 1) ? 2 : -2;
  dvdColor();
  lv_obj_set_pos(dvd, dvdX, dvdY);
  dvdTimer = lv_timer_create(dvdStep, 30, nullptr);
}

void ui_sleep() {
  if (saverOn) return;
  saverOn = true;
  if (layout_pin().length()) ui_lock();
  if (cfg.saverMode == "haus") {
    saverScr = lv_obj_create(lv_layer_top());
    lv_obj_set_size(saverScr, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_radius(saverScr, 0, 0);
    lv_obj_set_style_border_width(saverScr, 0, 0);
    lv_obj_set_style_pad_all(saverScr, 0, 0);
    lv_obj_set_style_bg_color(saverScr, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(saverScr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(saverScr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_update_layout(saverScr);
    dvdCreate();
  } else if (cfg.saverMode == "uhr") {
    saverScr = lv_obj_create(lv_layer_top());
    lv_obj_set_size(saverScr, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_radius(saverScr, 0, 0);
    lv_obj_set_style_border_width(saverScr, 0, 0);
    lv_obj_set_style_bg_color(saverScr, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(saverScr, LV_OPA_COVER, 0);
    saverTime = lv_label_create(saverScr);
    lv_obj_set_style_text_font(saverTime, &kw_font_64, 0);
    lv_obj_set_style_text_color(saverTime, lv_color_hex(0xC8CCD2), 0);
    lv_obj_align(saverTime, LV_ALIGN_CENTER, 0, -20);
    saverDate = lv_label_create(saverScr);
    lv_obj_set_style_text_font(saverDate, &kw_font_20, 0);
    lv_obj_set_style_text_color(saverDate, lv_color_hex(0x7A808A), 0);
    lv_obj_align(saverDate, LV_ALIGN_CENTER, 0, 40);
    lv_label_set_text(saverTime, "");
    lv_label_set_text(saverDate, "");
  }
}

void ui_wake() {
  if (!saverOn) return;
  saverOn = false;
  if (dvdTimer) {
    lv_timer_delete(dvdTimer);
    dvdTimer = nullptr;
  }
  dvd = nullptr;
  if (saverScr) {
    lv_obj_delete(saverScr);
    saverScr = nullptr;
  }
}

void ui_theme_refresh() {
  setTheme(wantDark());
  styleBase();
  layout_rebuild();
}

void ui_set_page(int idx) { layout_set_page(idx); }

// ---------- Helligkeit ----------
static uint8_t targetBrightness() {
  struct tm tm;
  bool night = false;
  if (cfg.nightOn && time_ok() && getLocalTime(&tm, 0))
    night = in_window(tm.tm_hour * 60 + tm.tm_min, minutes_of(cfg.nightFrom), minutes_of(cfg.nightTo));
  uint8_t b = night ? cfg.nightBright : cfg.bright;
  if (saverOn) {
    if (cfg.saverMode == "schwarz") return 0;
    b = min(b, cfg.saverBright);
  }
  return b;
}

// ---------- Hauptschleife ----------
static void updateStatus() {
  // Hinweis-Bildschirm je nach Zustand
  if (kw_standard()) {  // ohne HA: WLAN ist freiwillig, Layout kommt aus dem Designer
    if (layout_error().length()) ui_message(ICO_GEAR, "Standard-Firmware", layout_error() + "\n\nPanel: " + cfg.panel + "\nFirmware " + kw_version());
    else if (layout_loaded()) ui_clear_message();
  } else if (!cfg.ssid.length()) {
    ui_message(ICO_GEAR, "Willkommen bei KiraWT32",
               "Bitte über USB einrichten:\ndevsven.de/Key/WT32\n\nPanel: " + cfg.panel + "\nFirmware " + kw_version());
  } else if (!net_ok()) {
    if (!layout_loaded()) ui_message(ICO_WIFI, "Verbinde mit WLAN …", cfg.ssid);
  } else if (!cfg.haUrl.length() || !cfg.haToken.length()) {
    ui_message(ICO_HOME, "Home Assistant fehlt", "Bitte HA-Adresse und Token im Loader eintragen.\nIP: " + net_ip());
  } else if (ha_auth_failed()) {
    ui_message(ICO_WARN, "Token ungültig", "Home Assistant hat den Token abgelehnt.\nBitte im Loader neu eintragen.");
  } else if (!ha_ok() && !layout_loaded()) {
    ui_message(ICO_HOME, "Verbinde mit Home Assistant …", cfg.haUrl);
  } else if (layout_error().length()) {
    ui_message(ICO_WARN, "Layout", layout_error());
  } else if (layout_loaded()) {
    ui_clear_message();
  }

  String st;
  if (cfg.ssid.length() && !net_ok()) st = ICO_WIFI;
  else if (!kw_standard() && net_ok() && cfg.haToken.length() && !ha_ok()) st = ICO_WARN;
  lv_obj_set_style_text_color(lblStatus, th.warn, 0);
  lv_label_set_text(lblStatus, st.c_str());
}

void ui_loop() {
  uint32_t now = millis();
  if (now - lastSec < 1000) return;
  lastSec = now;

  struct tm tm;
  if (time_ok() && getLocalTime(&tm, 0)) {
    char buf[8];
    strftime(buf, sizeof(buf), "%H:%M", &tm);
    lv_label_set_text(lblClock, buf);
    if (saverScr && cfg.saverMode == "uhr") {
      lv_label_set_text(saverTime, buf);
      lv_label_set_text_fmt(saverDate, "%s, %d. %s", WOCHENTAG[tm.tm_wday], tm.tm_mday, MONAT[tm.tm_mon]);
    }
  }

  // Bildschirmschoner
  if (!saverOn && cfg.saverEnabled && cfg.saverSec > 0 && board_idle_ms() > cfg.saverSec * 1000UL && !popup) ui_sleep();
  // Sperre ohne Schoner nach Zeit
  if (!locked && layout_pin().length() && layout_lock_after_s() > 0 && board_idle_ms() > layout_lock_after_s() * 1000UL) ui_lock();

  board_set_brightness(targetBrightness());

  if (wantDark() != darkActive) ui_theme_refresh();
  updateStatus();
}
