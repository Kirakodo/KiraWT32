// KiraWT32 – gemeinsame Deklarationen
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <lvgl.h>
#include <functional>
#include <map>
#include <vector>

#ifndef KW_VERSION
#define KW_VERSION ""
#endif
const char *kw_version();

// ---------------- Icons (FontAwesome 6 Solid, in den kw_font_* enthalten) ----------------
#define ICO_LIGHT      "\xEF\x83\xAB" // F0EB
#define ICO_POWER      "\xEF\x80\x91" // F011
#define ICO_TOGGLE_ON  "\xEF\x88\x85" // F205
#define ICO_TOGGLE_OFF "\xEF\x88\x84" // F204
#define ICO_TEMP       "\xEF\x8B\x89" // F2C9
#define ICO_DROP       "\xEF\x81\x83" // F043
#define ICO_SUN        "\xEF\x86\x85" // F185
#define ICO_MOON       "\xEF\x86\x86" // F186
#define ICO_CLOUD      "\xEF\x83\x82" // F0C2
#define ICO_RAIN       "\xEF\x9C\xBD" // F73D
#define ICO_CLOUD_SUN  "\xEF\x9B\x84" // F6C4
#define ICO_SNOW       "\xEF\x8B\x9C" // F2DC
#define ICO_BOLT       "\xEF\x83\xA7" // F0E7
#define ICO_FOG        "\xEF\x9D\x9F" // F75F
#define ICO_WIND       "\xEF\x9C\xAE" // F72E
#define ICO_POUR       "\xEF\x9D\x80" // F740
#define ICO_CLOUD_MOON "\xEF\x9B\x83" // F6C3
#define ICO_HOME       "\xEF\x80\x95" // F015
#define ICO_FIRE       "\xEF\x81\xAD" // F06D
#define ICO_UP         "\xEF\x81\xB7" // F077
#define ICO_DOWN       "\xEF\x81\xB8" // F078
#define ICO_LEFT       "\xEF\x81\x93" // F053
#define ICO_RIGHT      "\xEF\x81\x94" // F054
#define ICO_STOP       "\xEF\x81\x8D" // F04D
#define ICO_PLAY       "\xEF\x81\x8B" // F04B
#define ICO_PAUSE      "\xEF\x81\x8C" // F04C
#define ICO_NEXT       "\xEF\x81\x91" // F051
#define ICO_PREV       "\xEF\x81\x88" // F048
#define ICO_VOLUME     "\xEF\x80\xA8" // F028
#define ICO_LOCK       "\xEF\x80\xA3" // F023
#define ICO_UNLOCK     "\xEF\x8F\x81" // F3C1
#define ICO_SHIELD     "\xEF\x8F\xAD" // F3ED
#define ICO_CAMERA     "\xEF\x80\xB0" // F030
#define ICO_VIDEO      "\xEF\x80\xBD" // F03D
#define ICO_SCENE      "\xEE\x8B\x8A" // E2CA
#define ICO_PLUS       "\xEF\x81\xA7" // F067
#define ICO_MINUS      "\xEF\x81\xA8" // F068
#define ICO_CLOSE      "\xEF\x80\x8D" // F00D
#define ICO_OK         "\xEF\x80\x8C" // F00C
#define ICO_GEAR       "\xEF\x80\x93" // F013
#define ICO_WIFI       "\xEF\x87\xAB" // F1EB
#define ICO_WARN       "\xEF\x81\xB1" // F071
#define ICO_BELL       "\xEF\x83\xB3" // F0F3
#define ICO_BACKSPACE  "\xEF\x95\x9A" // F55A
#define ICO_FAN        "\xEF\xA1\xA3" // F863
#define ICO_PLUG       "\xEF\x87\xA6" // F1E6
#define ICO_BARS       "\xEF\x83\x89" // F0C9
#define ICO_INFO       "\xEF\x81\x9A" // F05A
#define ICO_PALETTE    "\xEF\x94\xBF" // F53F

// ---------------- Einstellungen (NVS) ----------------
struct Settings {
  String ssid, pass;
  String haUrl, haToken;
  String panel;            // Name des Panels -> Layout-Datei <panel>.json
  uint8_t rotation = 0;    // 0 hoch, 1 quer, 2 hoch gedreht, 3 quer gedreht
  String theme = "auto";   // auto | hell | dunkel
  uint8_t bright = 80;     // 5..100 %
  bool nightOn = false;
  String nightFrom = "22:00", nightTo = "06:30";
  uint8_t nightBright = 15;
  String saverMode = "uhr"; // uhr | haus | dunkel | schwarz
  bool saverEnabled = true;
  String modus = "ha";
  bool webOn = true;      // Zugriff über WLAN (Brückenfenster der KeyLink-Seiten)
  String webPass;         // optionales Kennwort dafür    // ha = Home-Assistant-Panel, standard = ohne HA (Layout aus dem Designer)
  uint8_t otaHours = 6;   // automatische Update-Prüfung alle n Stunden
  uint16_t saverSec = 120;  // 0 = nie
  uint8_t saverBright = 10;
  bool popups = true;
  bool otaAuto = true;
  String otaUrl = "https://api.github.com/repos/Kirakodo/KiraWT32/releases/latest";
  String tz = "CET-1CEST,M3.5.0,M10.5.0/3";
  String layoutPath = "/local/kirawt32/{panel}.json";
  // Oberfläche
  String source = "dashboard";  // dashboard | datei
  String dashboard = "";        // url_path des HA-Dashboards; leer = wie Panelname, "lovelace" = Standard-Dashboard
  String nav = "tabs";          // tabs | wischen
  uint8_t cols = 0;             // 0 = automatisch
  String pin = "";              // PIN-Sperre, leer = aus
  uint16_t lockSec = 0, homeSec = 0;
  // MQTT (Geräte-Entitäten in HA)
  bool mqttOn = false;
  String mqttHost, mqttUser, mqttPass;
  uint16_t mqttPort = 1883;
  // GPIO-Erweiterungen (JSON-Array)
  String gpio = "[]";
  // NeonPlan 3D: nativ (3D/2D gezeichnet) | liste (Kacheln) | bild (Screenshot, z. B. Puppet-Add-on)
  String npMode = "nativ";
  String npImage = "";        // leer = Puppet-Bild der aktuellen Ansicht; camera./image.-Entität; :10000/pfad; http(s)://…
  uint16_t npSec = 30;        // Bild neu laden alle n Sekunden
};
extern Settings cfg;
void settings_load();
void settings_save();
void settings_reset();
bool settings_apply_json(JsonObjectConst in);   // true = Neustart nötig
void settings_to_json(JsonObject out);          // ohne Geheimnisse
void settings_to_json_full(JsonObject out);
String settings_default_panel();

// ---------------- Hardware / Anzeige ----------------
void board_init();
void board_loop();
void board_set_brightness(uint8_t percent);
uint32_t board_idle_ms();          // Zeit seit letzter Berührung
void board_touch_block_until_release();
int board_width();
int board_height();
bool board_jpg_to_rgb565(const uint8_t *jpg, size_t len, uint16_t *out, int w, int h);

// ---------------- Netzwerk ----------------
void net_init();
void net_loop();
bool net_ok();
bool time_ok();
String net_ip();
String net_mac();
void net_scan(JsonArray out);

// ---------------- Home Assistant ----------------
struct Entity {
  String state;
  JsonDocument attr;
  bool valid = false;
  Entity();
};
using EntityCb = std::function<void(const String &id, const Entity &e)>;
using EventCb = std::function<void(JsonObjectConst data)>;
void ha_init();
void ha_loop();
bool ha_ok();
bool ha_auth_failed();
const Entity *ha_get(const String &id);
void ha_watch(const String &id, EntityCb cb);   // Callback bei jeder Änderung
void ha_clear_watches();
void ha_resubscribe();                           // nach neuem Layout
void ha_call(const String &domain, const String &service, const String &entity, JsonObjectConst data = JsonObjectConst());
void ha_on_command(EventCb cb);                  // Ereignis kirawt32_befehl
bool ha_http_get(const String &path, String *body, uint8_t **bin, size_t *binLen, int *status);
bool ha_parse_url(String &host, uint16_t &port, bool &ssl);

// ---------------- Oberfläche ----------------
struct Theme {
  lv_color_t bg, card, cardOn, text, textDim, accent, warn, ok;
  bool dark;
};
extern Theme th;
void ui_init();
void ui_loop();
void ui_message(const char *icon, const String &title, const String &text);  // Vollbild-Hinweis
void ui_clear_message();
void ui_popup(const String &title, const String &text, uint32_t seconds);
void ui_lock();
bool ui_locked();
void ui_set_page(int idx);
void ui_wake();
void ui_sleep();
bool ui_saver_active();
void ui_theme_refresh();
void ui_show_header(bool on);        // Kopfzeile ein/aus (Designer-Layouts)
lv_obj_t *ui_root();                // Container für das Layout
void ui_set_title(const String &t);

// ---------------- Layout ----------------
void layout_init();
void layout_loop();
void layout_reload(bool force);
void layout_rebuild();
String layout_error();
bool layout_loaded();
int layout_page_count();
void layout_set_page(int idx);
const String &layout_pin();
uint32_t layout_lock_after_s();

// ---------------- Dashboard (Lovelace) ----------------
bool lovelace_convert(JsonVariantConst cfg, JsonDocument &out, String &err);

// ---------------- GPIO / MQTT ----------------
struct GpioPin {
  uint8_t pin;
  String mode;  // eingang | ausgang | analog | pwm
  String name;
  bool invert = false, pullup = true;
  int value = 0;      // aktueller Wert (0/1, mV oder 0..100 %)
  int lastRaw = -1;
  uint32_t changedAt = 0, lastRead = 0;
};
extern std::vector<GpioPin> gpios;
void gpio_init();
void gpio_loop();
bool gpio_set(int pin, int value);   // ausgang (0/1) oder pwm (0..100)
void gpio_allowed(JsonArray out);
void mqtt_init();
void mqtt_loop();
bool mqtt_ok();
void mqtt_publish_gpio(const GpioPin &g);
void mqtt_publish_state();
void ha_fire(const char *eventType, JsonObjectConst data);
using ResultCb = std::function<void(bool ok, JsonVariantConst result)>;
void ha_request(JsonDocument &cmd, ResultCb cb);
void ha_on_event(const char *eventType, EventCb cb);
void ha_stream(JsonDocument &cmd, EventCb cb);   // Abo mit eigenen Ereignissen (Callback bekommt "event"), endet bei ha_clear_watches
const String &ha_user_name();                     // Name des HA-Benutzers zum Token
String md_plain(String s);                        // Markdown grob in Klartext
extern uint32_t tiles_gen;                        // ändert sich bei jedem Neuaufbau (für verspätete Antworten)
int ui_current_page();
uint8_t ui_brightness();
bool ui_display_on();

// ---------------- Kacheln ----------------
struct TileCtx {
  JsonObjectConst def;
  lv_obj_t *parent;
  int w, h;
};
lv_obj_t *tile_create(const TileCtx &ctx);
void tiles_loop();      // z. B. Kamera-Aktualisierung
void tiles_reset();

// ---------------- USB-Einstellungen / Befehle ----------------
void usb_init();
void usb_loop();
void kw_handle(JsonObjectConst in, JsonDocument &out);  // gemeinsamer Befehlssatz für USB und WLAN
void web_init();
void web_loop();

// ---------------- OTA ----------------
void ota_init();
void ota_loop();
void ota_check_now(bool install);
String ota_status();
void ota_to_json(JsonObject o);
void ota_check_sync();

// ---------------- Zertifikate ----------------
extern const char KW_ROOT_CA[];

// ---------------- Hilfen ----------------
String fmt_state(const Entity *e, const char *fallback = "–");
int minutes_of(const String &hhmm);
bool in_window(int nowMin, int fromMin, int toMin);

// ---------------- Standard-Betrieb (ohne HA) ----------------
inline bool kw_standard() { return cfg.modus == "standard"; }
void kw_command(JsonObjectConst d);              // Befehl wie kirawt32_befehl (auch per MQTT .../befehl)
// Dateien im Panel-Speicher (LittleFS): Designer-Layout und Bilder
void fs_init();
bool fs_ok();
bool fs_write_part(const String &name, int part, bool last, const char *b64, String &err);
bool fs_read(const String &name, String &out);
bool fs_read_bin(const String &name, uint8_t **buf, size_t *len);  // PSRAM, mit heap_caps_free freigeben
void fs_info(JsonObject o);
bool fs_read_part(const String &name, size_t from, size_t len, String &b64, size_t &total);
bool fs_remove(const String &name);
// MQTT für Designer-Elemente
using TextCb = std::function<void(const String &topic, const String &payload)>;
void mqtt_sub(const String &topic, TextCb cb);
void mqtt_clear_subs();
bool mqtt_pub(const String &topic, const String &payload, bool retain = false);
// GPIO für Designer-Elemente
using GpioCb = std::function<void(int value)>;
void gpio_watch(int pin, GpioCb cb);
void gpio_clear_watches();
int gpio_get(int pin);  // -1 = Pin nicht eingerichtet
// HTTP (Designer-Aktionen, Statusabfragen): im Hintergrund-Task, Ergebnis im Haupt-Task
using HttpCb = std::function<void(int code, const String &body)>;
bool kw_http(const String &method, const String &url, const String &body);  // synchron
int kw_http_body(const String &method, const String &url, const String &body, String *resp, const String &headers);
void http_init();
void http_loop();
bool http_async(const String &method, const String &url, const String &body, HttpCb cb, const String &headers = "");
int http_pending();
// Designer-Elemente (typ "d_…")
lv_obj_t *dtile_create(const TileCtx &c);
void dtiles_reset();
void dtiles_loop();
// NeonPlan 3D (Grundriss aus der HA-Integration neonplan3d)
lv_obj_t *neonplan_create(const TileCtx &c);
void neonplan_reset();
void neonplan_loop();
