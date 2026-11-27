// Automatische Updates über GitHub Pages (manifest.json wie beim Web-Installer, plus "ota"-Feld)
#include "kw.h"
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <WiFiClientSecure.h>

static uint32_t lastCheck = 0;
static bool firstDone = false;
static bool pending = false, pendingInstall = false;
static String status = "noch nicht geprüft";

String ota_status() { return status; }

static int cmpVer(const String &a, const String &b) {
  int x[3] = {0}, y[3] = {0};
  sscanf(a.c_str(), "%d.%d.%d", &x[0], &x[1], &x[2]);
  sscanf(b.c_str(), "%d.%d.%d", &y[0], &y[1], &y[2]);
  for (int i = 0; i < 3; i++)
    if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
  return 0;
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
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(cl, cfg.otaUrl)) { status = "URL ungültig"; return; }
  int code = http.GET();
  if (code != 200) {
    status = "Manifest nicht erreichbar (" + String(code) + ")";
    http.end();
    return;
  }
  JsonDocument m;
  DeserializationError e = deserializeJson(m, http.getString());
  http.end();
  if (e) { status = "Manifest fehlerhaft"; return; }
  String ver = m["version"] | "";
  String bin = m["ota"] | "";
  if (!ver.length() || !bin.length()) { status = "Manifest ohne version/ota"; return; }
  if (cmpVer(ver, kw_version()) <= 0) { status = "aktuell (" + String(kw_version()) + ")"; return; }
  status = "Update verfügbar: " + ver;
  if (!install) return;
  String url = bin.startsWith("http") ? bin : cfg.otaUrl.substring(0, cfg.otaUrl.lastIndexOf('/') + 1) + bin;
  Serial.printf("OTA: installiere %s von %s\n", ver.c_str(), url.c_str());
  ui_message(ICO_DOWN, "Update wird installiert …", "Version " + ver + "\nBitte nicht ausschalten.");
  lv_timer_handler();
  delay(50);
  lv_timer_handler();
  httpUpdate.rebootOnUpdate(true);
  httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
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
  // Erste Prüfung 60 s nach dem Start, danach alle 6 Stunden; nur wenn niemand bedient
  if ((!firstDone && now > 60000) || (firstDone && now - lastCheck > 6UL * 3600 * 1000)) {
    if (board_idle_ms() < 30000) return;
    firstDone = true;
    lastCheck = now;
    check(true);
  }
}
