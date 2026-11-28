// Einstellungen: als JSON im NVS gespeichert, gesetzt über USB (Loader)
#include "kw.h"
#include <Preferences.h>
#include <WiFi.h>

Settings cfg;
static Preferences prefs;

const char *kw_version() {
  static const char *v = (strlen(KW_VERSION) ? KW_VERSION : "0.0.0-dev");
  return v;
}

String settings_default_panel() {
  uint64_t mac = ESP.getEfuseMac();
  char buf[24];
  snprintf(buf, sizeof(buf), "kirawt32-%02x%02x", (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
  return String(buf);
}

static uint8_t clampU8(int v, int lo, int hi) { return (uint8_t)constrain(v, lo, hi); }

static bool validHHMM(const String &s) { return minutes_of(s) >= 0; }

bool settings_apply_json(JsonObjectConst in) {
  bool restart = false;
  auto str = [&](const char *key, String &dst, bool secret = false, bool needsRestart = true) {
    if (!in[key].is<const char *>()) return;
    String v = in[key].as<const char *>();
    v.trim();
    if (secret && v.length() == 0) return;  // leeres Feld = altes Passwort behalten
    if (v != dst) { dst = v; if (needsRestart) restart = true; }
  };
  str("wlan_ssid", cfg.ssid);
  str("wlan_passwort", cfg.pass, true);
  str("ha_url", cfg.haUrl);
  str("ha_token", cfg.haToken, true);
  str("panel_name", cfg.panel);
  str("theme", cfg.theme, false, false);
  str("nacht_von", cfg.nightFrom, false, false);
  str("nacht_bis", cfg.nightTo, false, false);
  str("schoner_modus", cfg.saverMode, false, false);
  str("ota_url", cfg.otaUrl, false, false);
  str("zeitzone", cfg.tz);
  str("layout_pfad", cfg.layoutPath);
  str("layout_quelle", cfg.source);
  str("navigation", cfg.nav, false, false);
  str("neonplan", cfg.npMode, false, false);
  str("neonplan_bild", cfg.npImage, false, false);
  str("pin", cfg.pin, false, false);
  str("mqtt_host", cfg.mqttHost);
  str("mqtt_benutzer", cfg.mqttUser);
  str("mqtt_passwort", cfg.mqttPass, true);
  str("wlan_kennwort", cfg.webPass, true, false);
  if (in["wlan_kennwort_loeschen"] | false) cfg.webPass = "";
  if (in["wlan_zugriff"].is<bool>()) cfg.webOn = in["wlan_zugriff"].as<bool>();
  if (in["dashboard"].is<const char *>()) {
    // Erlaubt: "dashboard-wt32", "/dashboard-wt32/0" oder kompletter Link
    String d = in["dashboard"].as<const char *>();
    d.trim();
    int sch = d.indexOf("://");
    if (sch >= 0) {
      d = d.substring(sch + 3);
      int sl = d.indexOf('/');
      d = sl >= 0 ? d.substring(sl) : String("");
    }
    while (d.startsWith("/")) d.remove(0, 1);
    int sl = d.indexOf('/');
    if (sl >= 0) d = d.substring(0, sl);
    int qm = d.indexOf('?');
    if (qm >= 0) d = d.substring(0, qm);
    if (d != cfg.dashboard) cfg.dashboard = d;
  }
  if (in["neonplan_takt"].is<int>()) cfg.npSec = (uint16_t)constrain(in["neonplan_takt"].as<int>(), 5, 3600);
  if (in["spalten"].is<int>()) cfg.cols = clampU8(in["spalten"].as<int>(), 0, 6);
  if (in["sperre_sekunden"].is<int>()) cfg.lockSec = (uint16_t)constrain(in["sperre_sekunden"].as<int>(), 0, 7200);
  if (in["startseite_nach"].is<int>()) cfg.homeSec = (uint16_t)constrain(in["startseite_nach"].as<int>(), 0, 7200);
  if (in["mqtt_aktiv"].is<bool>()) {
    bool v = in["mqtt_aktiv"].as<bool>();
    if (v != cfg.mqttOn) { cfg.mqttOn = v; restart = true; }
  }
  if (in["mqtt_port"].is<int>()) {
    uint16_t v = (uint16_t)constrain(in["mqtt_port"].as<int>(), 1, 65535);
    if (v != cfg.mqttPort) { cfg.mqttPort = v; restart = true; }
  }
  if (in["gpio"].is<JsonArrayConst>()) {
    String g;
    serializeJson(in["gpio"], g);
    if (g != cfg.gpio) { cfg.gpio = g; restart = true; }
  } else if (in["gpio"].is<const char *>()) {
    String g = in["gpio"].as<const char *>();
    if (g.length() && g != cfg.gpio) { cfg.gpio = g; restart = true; }
  }
  if (in["ausrichtung"].is<int>()) {
    uint8_t r = clampU8(in["ausrichtung"].as<int>(), 0, 3);
    if (r != cfg.rotation) { cfg.rotation = r; restart = true; }
  }
  if (in["helligkeit"].is<int>()) cfg.bright = clampU8(in["helligkeit"].as<int>(), 5, 100);
  if (in["nacht_aktiv"].is<bool>()) cfg.nightOn = in["nacht_aktiv"].as<bool>();
  if (in["nacht_helligkeit"].is<int>()) cfg.nightBright = clampU8(in["nacht_helligkeit"].as<int>(), 0, 100);
  if (in["schoner_sekunden"].is<int>()) cfg.saverSec = (uint16_t)constrain(in["schoner_sekunden"].as<int>(), 0, 7200);
  if (in["schoner_helligkeit"].is<int>()) cfg.saverBright = clampU8(in["schoner_helligkeit"].as<int>(), 0, 100);
  if (in["modus"].is<const char *>()) {
    String m = in["modus"].as<const char *>();
    m = m == "standard" ? "standard" : "ha";
    if (m != cfg.modus) restart = true;
    cfg.modus = m;
  }
  if (in["update_stunden"].is<int>()) cfg.otaHours = clampU8(in["update_stunden"].as<int>(), 1, 168);
  if (in["schoner_aktiv"].is<bool>()) cfg.saverEnabled = in["schoner_aktiv"].as<bool>();
  if (in["popups"].is<bool>()) cfg.popups = in["popups"].as<bool>();
  if (in["ota_auto"].is<bool>()) cfg.otaAuto = in["ota_auto"].as<bool>();

  if (cfg.panel.length() == 0) cfg.panel = settings_default_panel();
  // Panelname nur a-z 0-9 - _ (wird Dateiname in HA)
  String p;
  for (char c : cfg.panel) {
    c = tolower(c);
    if (isalnum(c) || c == '-' || c == '_') p += c;
  }
  cfg.panel = p.length() ? p : settings_default_panel();
  if (cfg.source != "datei") cfg.source = "dashboard";
  if (cfg.nav != "wischen") cfg.nav = "tabs";
  if (cfg.npMode != "liste" && cfg.npMode != "bild") cfg.npMode = "nativ";
  if (cfg.theme != "hell" && cfg.theme != "dunkel") cfg.theme = "auto";
  if (cfg.saverMode == "aus") { cfg.saverEnabled = false; cfg.saverMode = "uhr"; }  // alte Einstellung
  if (cfg.saverMode != "haus" && cfg.saverMode != "dunkel" && cfg.saverMode != "schwarz") cfg.saverMode = "uhr";
  if (!validHHMM(cfg.nightFrom)) cfg.nightFrom = "22:00";
  if (!validHHMM(cfg.nightTo)) cfg.nightTo = "06:30";
  while (cfg.haUrl.endsWith("/")) cfg.haUrl.remove(cfg.haUrl.length() - 1);
  return restart;
}

static void toJson(JsonObject o, bool secrets) {
  o["wlan_ssid"] = cfg.ssid;
  o["ha_url"] = cfg.haUrl;
  o["panel_name"] = cfg.panel;
  o["ausrichtung"] = cfg.rotation;
  o["theme"] = cfg.theme;
  o["helligkeit"] = cfg.bright;
  o["nacht_aktiv"] = cfg.nightOn;
  o["nacht_von"] = cfg.nightFrom;
  o["nacht_bis"] = cfg.nightTo;
  o["nacht_helligkeit"] = cfg.nightBright;
  o["schoner_aktiv"] = cfg.saverEnabled;
  o["update_stunden"] = cfg.otaHours;
  o["modus"] = cfg.modus;
  o["wlan_zugriff"] = cfg.webOn;
  o["schoner_modus"] = cfg.saverMode;
  o["schoner_sekunden"] = cfg.saverSec;
  o["schoner_helligkeit"] = cfg.saverBright;
  o["popups"] = cfg.popups;
  o["ota_auto"] = cfg.otaAuto;
  o["ota_url"] = cfg.otaUrl;
  o["zeitzone"] = cfg.tz;
  o["layout_pfad"] = cfg.layoutPath;
  o["layout_quelle"] = cfg.source;
  o["dashboard"] = cfg.dashboard;
  o["navigation"] = cfg.nav;
  o["spalten"] = cfg.cols;
  o["neonplan"] = cfg.npMode;
  o["neonplan_bild"] = cfg.npImage;
  o["neonplan_takt"] = cfg.npSec;
  o["pin"] = cfg.pin;
  o["sperre_sekunden"] = cfg.lockSec;
  o["startseite_nach"] = cfg.homeSec;
  o["mqtt_aktiv"] = cfg.mqttOn;
  o["mqtt_host"] = cfg.mqttHost;
  o["mqtt_port"] = cfg.mqttPort;
  o["mqtt_benutzer"] = cfg.mqttUser;
  {
    JsonDocument g;
    if (!deserializeJson(g, cfg.gpio)) o["gpio"] = g.as<JsonArrayConst>();
    else o["gpio"].to<JsonArray>();
  }
  if (secrets) {
    o["mqtt_passwort"] = cfg.mqttPass;
    o["wlan_passwort"] = cfg.pass;
    o["ha_token"] = cfg.haToken;
    o["wlan_kennwort"] = cfg.webPass;
  } else {
    o["wlan_kennwort_gesetzt"] = cfg.webPass.length() > 0;
    o["wlan_passwort_gesetzt"] = cfg.pass.length() > 0;
    o["ha_token_gesetzt"] = cfg.haToken.length() > 0;
    o["mqtt_passwort_gesetzt"] = cfg.mqttPass.length() > 0;
  }
}

void settings_to_json(JsonObject out) { toJson(out, false); }
void settings_to_json_full(JsonObject out) { toJson(out, true); }  // für Backups (mit Passwörtern)

void settings_load() {
  prefs.begin("kirawt32", true);
  String s = prefs.getString("cfg", "");
  prefs.end();
  if (s.length()) {
    JsonDocument d;
    if (!deserializeJson(d, s)) {
      JsonObjectConst o = d.as<JsonObjectConst>();
      settings_apply_json(o);
      // Geheimnisse direkt (apply ignoriert leere Werte, hier ok)
    }
  }
  if (cfg.panel.length() == 0) cfg.panel = settings_default_panel();
}

void settings_save() {
  JsonDocument d;
  toJson(d.to<JsonObject>(), true);
  String s;
  serializeJson(d, s);
  prefs.begin("kirawt32", false);
  prefs.putString("cfg", s);
  prefs.end();
}

void settings_reset() {
  prefs.begin("kirawt32", false);
  prefs.clear();
  prefs.end();
  cfg = Settings();
  cfg.panel = settings_default_panel();
}

// ---------- Hilfen ----------
int minutes_of(const String &hhmm) {
  int h, m;
  if (sscanf(hhmm.c_str(), "%d:%d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return -1;
  return h * 60 + m;
}

bool in_window(int now, int from, int to) {
  if (from < 0 || to < 0) return false;
  if (from == to) return false;
  if (from < to) return now >= from && now < to;
  return now >= from || now < to;  // über Mitternacht
}

String fmt_state(const Entity *e, const char *fallback) {
  if (!e || !e->valid) return fallback;
  String s = e->state;
  if (s == "unavailable") return "nicht verfügbar";
  if (s == "unknown") return "unbekannt";
  if (s == "on") return "an";
  if (s == "off") return "aus";
  // Zahlen mit Einheit, Dezimalpunkt -> Komma
  const char *u = e->attr["unit_of_measurement"] | "";
  char *end = nullptr;
  double v = strtod(s.c_str(), &end);
  if (end && *end == 0 && s.length()) {
    char buf[32];
    if (fabs(v - round(v)) < 0.001 && fabs(v) < 100000) snprintf(buf, sizeof(buf), "%.0f", v);
    else snprintf(buf, sizeof(buf), "%.1f", v);
    s = buf;
    s.replace(".", ",");
  }
  if (*u) { s += " "; s += u; }
  return s;
}
