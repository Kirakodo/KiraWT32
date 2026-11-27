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
  snprintf(buf, sizeof(buf), "wt32-%02x%02x", (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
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
  if (in["ausrichtung"].is<int>()) {
    uint8_t r = clampU8(in["ausrichtung"].as<int>(), 0, 3);
    if (r != cfg.rotation) { cfg.rotation = r; restart = true; }
  }
  if (in["helligkeit"].is<int>()) cfg.bright = clampU8(in["helligkeit"].as<int>(), 5, 100);
  if (in["nacht_aktiv"].is<bool>()) cfg.nightOn = in["nacht_aktiv"].as<bool>();
  if (in["nacht_helligkeit"].is<int>()) cfg.nightBright = clampU8(in["nacht_helligkeit"].as<int>(), 0, 100);
  if (in["schoner_sekunden"].is<int>()) cfg.saverSec = (uint16_t)constrain(in["schoner_sekunden"].as<int>(), 0, 7200);
  if (in["schoner_helligkeit"].is<int>()) cfg.saverBright = clampU8(in["schoner_helligkeit"].as<int>(), 0, 100);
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
  if (cfg.theme != "hell" && cfg.theme != "dunkel") cfg.theme = "auto";
  if (cfg.saverMode != "aus" && cfg.saverMode != "dunkel" && cfg.saverMode != "schwarz") cfg.saverMode = "uhr";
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
  o["schoner_modus"] = cfg.saverMode;
  o["schoner_sekunden"] = cfg.saverSec;
  o["schoner_helligkeit"] = cfg.saverBright;
  o["popups"] = cfg.popups;
  o["ota_auto"] = cfg.otaAuto;
  o["ota_url"] = cfg.otaUrl;
  o["zeitzone"] = cfg.tz;
  o["layout_pfad"] = cfg.layoutPath;
  if (secrets) {
    o["wlan_passwort"] = cfg.pass;
    o["ha_token"] = cfg.haToken;
  } else {
    o["wlan_passwort_gesetzt"] = cfg.pass.length() > 0;
    o["ha_token_gesetzt"] = cfg.haToken.length() > 0;
  }
}

void settings_to_json(JsonObject out) { toJson(out, false); }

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
