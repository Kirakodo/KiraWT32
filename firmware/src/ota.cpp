// Automatische Updates direkt aus dem neuesten GitHub-Release
// (api.github.com/repos/<owner>/<repo>/releases/latest, Datei kirawt32-ota.bin).
// Alternativ geht auch eine manifest.json mit "version" und "ota".
#include "kw.h"
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <WiFiClientSecure.h>

static uint32_t lastCheck = 0;
static bool firstDone = false;
static bool pending = false, pendingInstall = false;
static String status = "noch nicht geprüft";
static String latest;           // neueste Version laut Quelle
static bool available = false;  // neuer als installiert
static bool checkedOnce = false;

static void check(bool install);
String ota_status() { return status; }

void ota_to_json(JsonObject o) {
  o["installiert"] = kw_version();
  o["neueste"] = latest;
  o["verfuegbar"] = available;
  o["geprueft"] = checkedOnce;
  o["status"] = status;
  o["automatisch"] = cfg.otaAuto;
  o["intervall_stunden"] = cfg.otaHours;
  // Minuten bis zur nächsten automatischen Prüfung
  uint32_t now = millis();
  uint32_t next = !firstDone ? (now < 60000 ? 60000 - now : 0) : (uint32_t)cfg.otaHours * 3600000UL - min((uint32_t)(now - lastCheck), (uint32_t)cfg.otaHours * 3600000UL);
  o["naechste_minuten"] = cfg.otaAuto ? (int)((next + 59999) / 60000) : -1;
}

// Sofort prüfen (blockiert einige Sekunden), ohne zu installieren
void ota_check_sync() {
  check(false);
  lastCheck = millis();
}

#ifndef KW_VARIANTE
#define KW_VARIANTE "4mb"
#endif
// Update-Datei passend zur Variante (4 MB: kirawt32-ota.bin, sonst kirawt32-<variante>-ota.bin)
static String otaAsset() {
  String v = KW_VARIANTE;
  return v == "4mb" ? String("kirawt32-ota.bin") : "kirawt32-" + v + "-ota.bin";
}

static int cmpVer(const String &a, const String &b) {
  int x[3] = {0}, y[3] = {0};
  sscanf(a.c_str(), "%d.%d.%d", &x[0], &x[1], &x[2]);
  sscanf(b.c_str(), "%d.%d.%d", &y[0], &y[1], &y[2]);
  for (int i = 0; i < 3; i++)
    if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
  // Testversion (z. B. 0.2.0-dev.7) ist älter als das fertige Release 0.2.0
  bool da = a.indexOf('-') >= 0, db = b.indexOf('-') >= 0;
  return da == db ? 0 : (da ? -1 : 1);
}

static void check(bool install) {
  if (!net_ok() || !cfg.otaUrl.startsWith("http")) return;
  WiFiClientSecure sec;
  WiFiClient plain;
  bool ssl = cfg.otaUrl.startsWith("https://");
  if (ssl) sec.setCACert(KW_ROOT_CA);
  WiFiClient &cl = ssl ? (WiFiClient &)sec : plain;
  HTTPClient http;
  http.setTimeout(10000);
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  http.setUserAgent("KiraWT32/" + String(kw_version()));
  if (!http.begin(cl, cfg.otaUrl)) { status = "URL ungültig"; return; }
  http.addHeader("Accept", "application/vnd.github+json");
  int code = http.GET();
  if (code != 200) {
    status = "Update-Quelle nicht erreichbar (" + String(code) + ")";
    http.end();
    return;
  }
  JsonDocument filter;
  filter["tag_name"] = true;
  filter["version"] = true;
  filter["ota"] = true;
  filter["assets"][0]["name"] = true;
  filter["assets"][0]["browser_download_url"] = true;
  JsonDocument m;
  DeserializationError e = deserializeJson(m, http.getString(), DeserializationOption::Filter(filter));
  http.end();
  if (e) { status = "Antwort fehlerhaft"; return; }
  String ver, bin;
  if (m["tag_name"].is<const char *>()) {  // GitHub-Release
    ver = m["tag_name"].as<const char *>();
    if (ver.startsWith("v")) ver.remove(0, 1);
    for (JsonObjectConst a : m["assets"].as<JsonArrayConst>())
      if (String(a["name"] | "") == otaAsset()) bin = a["browser_download_url"] | "";
  } else {  // manifest.json
    ver = m["version"] | "";
    bin = m["ota"] | "";
  }
  if (!ver.length() || !bin.length()) { status = "Kein Update im Release gefunden"; return; }
  latest = ver;
  checkedOnce = true;
  available = cmpVer(ver, kw_version()) > 0;
  if (!available) { status = "aktuell (" + String(kw_version()) + ")"; return; }
  status = "Update verfügbar: " + ver;
  if (!install) return;
  String url = bin.startsWith("http") ? bin : cfg.otaUrl.substring(0, cfg.otaUrl.lastIndexOf('/') + 1) + bin;
  Serial.printf("OTA: installiere %s von %s\n", ver.c_str(), url.c_str());
  ui_message(ICO_DOWN, "Update wird installiert …", "Version " + ver + "\nBitte nicht ausschalten.");
  lv_timer_handler();
  delay(50);
  lv_timer_handler();
  httpUpdate.rebootOnUpdate(true);
  httpUpdate.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  t_httpUpdate_return r = httpUpdate.update(cl, url);
  if (r == HTTP_UPDATE_FAILED) {
    status = "Update fehlgeschlagen: " + httpUpdate.getLastErrorString();
    Serial.println(status);
    ui_clear_message();
  }
}

void ota_init() {}

void ota_check_now(bool install) {
  pending = true;
  pendingInstall = install;
}

void ota_loop() {
  uint32_t now = millis();
  if (pending && net_ok()) {
    pending = false;
    check(pendingInstall);
    lastCheck = now;
    return;
  }
  if (!cfg.otaAuto || !net_ok()) return;
  // Erste Prüfung 60 s nach dem Start, danach alle cfg.otaHours Stunden; nur wenn niemand bedient
  if ((!firstDone && now > 60000) || (firstDone && now - lastCheck > (uint32_t)cfg.otaHours * 3600000UL)) {
    if (board_idle_ms() < 30000) return;
    firstDone = true;
    lastCheck = now;
    check(true);
  }
}
