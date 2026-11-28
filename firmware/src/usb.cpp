// Einstellungen über USB (Web Serial im Loader). Protokoll: eine JSON-Zeile pro Befehl,
// Antworten beginnen mit "@KW " gefolgt von JSON. Alle anderen Zeilen sind Log-Ausgaben.
#include "kw.h"

static String line;
static uint32_t restartAt = 0;

static void reply(JsonDocument &d) {
  Serial.print("@KW ");
  serializeJson(d, Serial);
  Serial.println();
}

static void info() {
  JsonDocument d;
  d["typ"] = "info";
  d["geraet"] = "KiraWT32";
  d["fw"] = kw_version();
  d["mac"] = net_mac();
  d["ip"] = net_ip();
  d["wlan"] = net_ok();
  d["ha"] = ha_ok();
  d["layout"] = layout_loaded();
  d["layout_fehler"] = layout_error();
  d["ota"] = ota_status();
  ota_to_json(d["update"].to<JsonObject>());
  d["mqtt"] = mqtt_ok();
  gpio_allowed(d["gpio_pins"].to<JsonArray>());
#ifdef KW_VARIANTE
  d["variante"] = KW_VARIANTE;
#endif
  d["flash_mb"] = ESP.getFlashChipSize() / (1024 * 1024);
  d["psram_mb"] = ESP.getPsramSize() / (1024 * 1024);
  d["psram_frei"] = ESP.getFreePsram();
  d["ram_frei"] = ESP.getFreeHeap();
  settings_to_json(d["cfg"].to<JsonObject>());
  reply(d);
}

static void handle(const String &l) {
  JsonDocument in;
  if (deserializeJson(in, l)) return;
  String cmd = in["cmd"] | "";
  JsonDocument out;
  if (cmd == "info") {
    info();
  } else if (cmd == "set") {
    bool restart = settings_apply_json(in["cfg"].as<JsonObjectConst>());
    settings_save();
    out["typ"] = "gespeichert";
    out["neustart"] = restart;
    reply(out);
    if (restart) restartAt = millis() + 800;
    else {
      ui_theme_refresh();
      layout_reload(true);
    }
  } else if (cmd == "backup") {
    out["typ"] = "backup";
    out["geraet"] = "KiraWT32";
    out["fw"] = kw_version();
    out["mac"] = net_mac();
    settings_to_json_full(out["cfg"].to<JsonObject>());
    reply(out);
  } else if (cmd == "scan") {
    out["typ"] = "scan";
    net_scan(out["netze"].to<JsonArray>());
    reply(out);
  } else if (cmd == "neustart") {
    out["typ"] = "ok";
    reply(out);
    restartAt = millis() + 300;
  } else if (cmd == "werksreset") {
    settings_reset();
    out["typ"] = "ok";
    reply(out);
    restartAt = millis() + 300;
  } else if (cmd == "update") {  // installieren (prüft vorher)
    out["typ"] = "ok";
    reply(out);
    ota_check_now(true);
  } else if (cmd == "update_pruefen") {
    ota_check_sync();
    out["typ"] = "update";
    ota_to_json(out["update"].to<JsonObject>());
    reply(out);
  } else if (cmd == "layout_neu") {
    layout_reload(true);
    out["typ"] = "ok";
    reply(out);
  } else {
    out["typ"] = "fehler";
    out["text"] = "Unbekannter Befehl";
    reply(out);
  }
}

void usb_init() {}

void usb_loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (line.length()) handle(line);
      line = "";
    } else if (line.length() < 4096) {
      line += c;
    }
  }
  if (restartAt && millis() > restartAt) {
    Serial.flush();
    ESP.restart();
  }
}
