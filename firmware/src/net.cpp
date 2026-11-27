// WLAN + Uhrzeit
#include "kw.h"
#include <WiFi.h>
#include <esp_sntp.h>

static uint32_t lastTry = 0;
static bool started = false;

void net_init() {
  WiFi.persistent(false);
  WiFi.setHostname(cfg.panel.c_str());  // Name im Router = Panelname (vor mode() setzen)
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  configTzTime(cfg.tz.c_str(), "pool.ntp.org", "time.cloudflare.com");
  if (cfg.ssid.length()) {
    WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
    started = true;
    lastTry = millis();
  }
}

void net_loop() {
  if (!started) return;
  if (WiFi.status() != WL_CONNECTED && millis() - lastTry > 30000) {
    lastTry = millis();
    WiFi.disconnect();
    WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
  }
}

bool net_ok() { return WiFi.status() == WL_CONNECTED; }

bool time_ok() {
  time_t now = time(nullptr);
  return now > 1700000000;
}

String net_ip() { return net_ok() ? WiFi.localIP().toString() : String(""); }
String net_mac() { return WiFi.macAddress(); }

void net_scan(JsonArray out) {
  int n = WiFi.scanNetworks(false, false);
  for (int i = 0; i < n && i < 30; i++) {
    String ssid = WiFi.SSID(i);
    if (!ssid.length()) continue;
    bool dup = false;
    for (JsonObject o : out)
      if (ssid == (const char *)o["ssid"]) { dup = true; break; }
    if (dup) continue;
    JsonObject o = out.add<JsonObject>();
    o["ssid"] = ssid;
    o["rssi"] = WiFi.RSSI(i);
    o["sicher"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
  }
  WiFi.scanDelete();
  if (started && WiFi.status() != WL_CONNECTED) WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
}
