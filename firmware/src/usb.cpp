// Befehle über USB (Web Serial) und WLAN (web.cpp). Protokoll USB: eine JSON-Zeile pro Befehl,
// Antworten beginnen mit "@KW " gefolgt von JSON. Alle anderen Zeilen sind Log-Ausgaben.
#include "kw.h"

static String line;
static uint32_t restartAt = 0;
static bool updatePending = false, reloadPending = false;

static void reply(JsonDocument &d) {
  Serial.print("@KW ");
  serializeJson(d, Serial);
  Serial.println();
}

static void info(JsonDocument &d) {
  d["typ"] = "info";
  d["geraet"] = "KiraWT32";
  d["fw"] = kw_version();
  d["modus"] = cfg.modus;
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
  d["breite"] = board_width();
  d["hoehe"] = board_height();
  fs_info(d["speicher"].to<JsonObject>());
  settings_to_json(d["cfg"].to<JsonObject>());
}

void kw_handle(JsonObjectConst in, JsonDocument &out) {
  String cmd = in["cmd"] | "";
  if (cmd == "info") {
    info(out);
  } else if (cmd == "set") {
    bool restart = settings_apply_json(in["cfg"].as<JsonObjectConst>());
    settings_save();
    out["typ"] = "gespeichert";
    out["neustart"] = restart;
    if (restart) restartAt = millis() + 800;
    else {
      ui_theme_refresh();
      reloadPending = true;
    }
  } else if (cmd == "backup") {
    out["typ"] = "backup";
    out["geraet"] = "KiraWT32";
    out["fw"] = kw_version();
    out["mac"] = net_mac();
    settings_to_json_full(out["cfg"].to<JsonObject>());
  } else if (cmd == "scan") {
    out["typ"] = "scan";
    net_scan(out["netze"].to<JsonArray>());
  } else if (cmd == "neustart") {
    out["typ"] = "ok";
    restartAt = millis() + 300;
  } else if (cmd == "werksreset") {
    settings_reset();
    out["typ"] = "ok";
    restartAt = millis() + 300;
  } else if (cmd == "update") {  // installieren (prüft vorher), nach der Antwort
    out["typ"] = "ok";
    updatePending = true;
  } else if (cmd == "update_pruefen") {
    ota_check_sync();
    out["typ"] = "update";
    ota_to_json(out["update"].to<JsonObject>());
  } else if (cmd == "layout_neu") {
    out["typ"] = "ok";
    reloadPending = true;
  } else if (cmd == "datei") {  // {name, teil, letzter, b64}: Datei stückweise schreiben
    String err;
    String name = in["name"] | "";
    if (fs_write_part(name, in["teil"] | 0, in["letzter"] | true, in["b64"] | "", err)) {
      out["typ"] = "ok";
      out["teil"] = in["teil"] | 0;
    } else {
      out["typ"] = "fehler";
      out["text"] = err;
    }
  } else if (cmd == "datei_lesen") {  // {name, ab}: Stück als Base64
    String b64;
    size_t total = 0, ab = in["ab"] | 0;
    if (fs_read_part(in["name"] | "", ab, 2400, b64, total)) {
      out["typ"] = "datei";
      out["name"] = in["name"] | "";
      out["ab"] = ab;
      out["groesse"] = total;
      out["b64"] = b64;
    } else {
      out["typ"] = "fehler";
      out["text"] = "Datei nicht gefunden";
    }
  } else if (cmd == "datei_loeschen") {
    out["typ"] = fs_remove(in["name"] | "") ? "ok" : "fehler";
    if (out["typ"] == "fehler") out["text"] = "Datei nicht gefunden";
  } else if (cmd == "speicher") {
    out["typ"] = "speicher";
    fs_info(out["speicher"].to<JsonObject>());
  } else if (cmd == "http") {  // Geräte-Assistent: Anfrage vom Panel aus (z. B. Hue koppeln, Lampen auflisten)
    String resp;
    int code = kw_http_body(in["methode"] | "GET", in["url"] | "", in["body"] | "", &resp, in["kopf"] | "");
    out["typ"] = "http";
    out["status"] = code;
    out["body"] = resp;
  } else if (cmd == "aktion") {  // wie kirawt32_befehl, z. B. zum Testen aus dem Designer
    kw_command(in["daten"].as<JsonObjectConst>());
    out["typ"] = "ok";
  } else {
    out["typ"] = "fehler";
    out["text"] = "Unbekannter Befehl";
  }
}

void usb_init() {}

static void handleLine(const String &l) {
  JsonDocument in;
  if (deserializeJson(in, l)) return;
  JsonDocument out;
  kw_handle(in.as<JsonObjectConst>(), out);
  reply(out);
}

void usb_loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (line.length()) handleLine(line);
      line = "";
    } else if (line.length() < 8192) {
      line += c;
    }
  }
  if (reloadPending) {
    reloadPending = false;
    layout_reload(true);
  }
  if (updatePending) {
    updatePending = false;
    ota_check_now(true);
  }
  if (restartAt && millis() > restartAt) {
    Serial.flush();
    ESP.restart();
  }
}
