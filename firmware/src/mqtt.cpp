// MQTT mit Home-Assistant-Discovery: Das Panel erscheint in HA als Gerät mit eigenen Entitäten
// (Helligkeit, Display, Seite, Neustart, Layout neu laden, WLAN, IP, Firmware, Bedienung, GPIOs).
#include "kw.h"
#include <PubSubClient.h>
#include <WiFi.h>

static WiFiClient net;
static PubSubClient mq(net);
static String base, devId;
static uint32_t lastTry = 0, lastState = 0;
static int lastBright = -1, lastPage = -1, lastDisp = -1, lastTouch = -1;

struct Sub { String topic; TextCb cb; };
static std::vector<Sub> subs;

static bool topicMatch(const String &f, const String &t) {
  if (f == t) return true;
  if (f.endsWith("#")) return t.startsWith(f.substring(0, f.length() - 1));
  int pf = 0, pt = 0;  // "+" als Platzhalter für eine Ebene
  while (pf < (int)f.length() && pt < (int)t.length()) {
    if (f[pf] == '+') {
      while (pt < (int)t.length() && t[pt] != '/') pt++;
      pf++;
    } else if (f[pf] == t[pt]) { pf++; pt++; }
    else return false;
  }
  return pf == (int)f.length() && pt == (int)t.length();
}

void mqtt_sub(const String &topic, TextCb cb) {
  if (!topic.length()) return;
  subs.push_back({topic, cb});
  if (mq.connected()) mq.subscribe(topic.c_str());
}

void mqtt_clear_subs() {
  for (auto &s : subs)
    if (mq.connected()) mq.unsubscribe(s.topic.c_str());
  subs.clear();
}

bool mqtt_pub(const String &topic, const String &payload, bool retain) {
  if (!mq.connected() || !topic.length()) return false;
  return mq.publish(topic.c_str(), payload.c_str(), retain);
}

static String t(const String &obj, const char *suffix = "") { return base + "/" + obj + suffix; }

static void devInfo(JsonObject dev) {
  dev["ids"].to<JsonArray>().add(devId);
  dev["name"] = cfg.panel;
  dev["mf"] = "KiraWT32";
  dev["mdl"] = "WT32-SC01";
  dev["sw"] = kw_version();
  if (net_ok()) dev["cu"] = "http://" + net_ip();
}

static void discover(const char *component, const String &obj, const String &name, std::function<void(JsonObject)> extra) {
  JsonDocument d;
  d["name"] = name;
  d["uniq_id"] = devId + "_" + obj;
  d["obj_id"] = cfg.panel + "_" + obj;
  d["avty_t"] = base + "/status";
  d["stat_t"] = t(obj);
  devInfo(d["dev"].to<JsonObject>());
  extra(d.as<JsonObject>());
  String topic = String("homeassistant/") + component + "/" + devId + "/" + obj + "/config";
  String payload;
  serializeJson(d, payload);
  mq.publish(topic.c_str(), payload.c_str(), true);
}

static String gpioObj(const GpioPin &g) { return "gpio" + String(g.pin); }

static void announce() {
  discover("number", "helligkeit", "Helligkeit", [](JsonObject o) {
    o["cmd_t"] = t("helligkeit", "/set");
    o["min"] = 5; o["max"] = 100; o["unit_of_meas"] = "%"; o["mode"] = "slider"; o["ic"] = "mdi:brightness-6";
  });
  discover("switch", "display", "Display", [](JsonObject o) {
    o["cmd_t"] = t("display", "/set"); o["ic"] = "mdi:monitor";
  });
  discover("number", "seite", "Seite", [](JsonObject o) {
    o["cmd_t"] = t("seite", "/set");
    o["min"] = 1; o["max"] = max(1, layout_page_count()); o["mode"] = "box"; o["ic"] = "mdi:book-open-page-variant";
  });
  discover("button", "neustart", "Neustart", [](JsonObject o) {
    o.remove("stat_t"); o["cmd_t"] = t("neustart", "/set"); o["dev_cla"] = "restart"; o["ent_cat"] = "config";
  });
  discover("button", "neu_laden", "Dashboard neu laden", [](JsonObject o) {
    o.remove("stat_t"); o["cmd_t"] = t("neu_laden", "/set"); o["ic"] = "mdi:refresh"; o["ent_cat"] = "config";
  });
  discover("button", "update", "Nach Update suchen", [](JsonObject o) {
    o.remove("stat_t"); o["cmd_t"] = t("update", "/set"); o["ic"] = "mdi:update"; o["ent_cat"] = "config";
  });
  discover("sensor", "wlan", "WLAN-Signal", [](JsonObject o) {
    o["dev_cla"] = "signal_strength"; o["unit_of_meas"] = "dBm"; o["ent_cat"] = "diagnostic"; o["stat_cla"] = "measurement";
  });
  discover("sensor", "ip", "IP-Adresse", [](JsonObject o) { o["ent_cat"] = "diagnostic"; o["ic"] = "mdi:ip-network"; });
  discover("sensor", "firmware", "Firmware", [](JsonObject o) { o["ent_cat"] = "diagnostic"; o["ic"] = "mdi:chip"; });
  discover("binary_sensor", "bedienung", "Bedienung", [](JsonObject o) {
    o["dev_cla"] = "occupancy"; o["pl_on"] = "ON"; o["pl_off"] = "OFF";
  });
  for (auto &g : gpios) {
    String obj = gpioObj(g);
    if (g.mode == "eingang")
      discover("binary_sensor", obj, g.name, [](JsonObject o) { o["pl_on"] = "ON"; o["pl_off"] = "OFF"; });
    else if (g.mode == "ausgang")
      discover("switch", obj, g.name, [obj](JsonObject o) { o["cmd_t"] = t(obj, "/set"); });
    else if (g.mode == "analog")
      discover("sensor", obj, g.name, [](JsonObject o) {
        o["dev_cla"] = "voltage"; o["unit_of_meas"] = "mV"; o["stat_cla"] = "measurement";
      });
    else if (g.mode == "pwm")
      discover("number", obj, g.name, [obj](JsonObject o) {
        o["cmd_t"] = t(obj, "/set"); o["min"] = 0; o["max"] = 100; o["unit_of_meas"] = "%"; o["mode"] = "slider";
      });
  }
}

void mqtt_publish_gpio(const GpioPin &g) {
  if (!mq.connected()) return;
  String v;
  if (g.mode == "eingang" || g.mode == "ausgang") v = g.value ? "ON" : "OFF";
  else v = String(g.value);
  mq.publish(t(gpioObj(g)).c_str(), v.c_str(), true);
}

void mqtt_publish_state() {
  if (!mq.connected()) return;
  lastBright = ui_brightness();
  lastPage = ui_current_page();
  lastDisp = ui_display_on();
  lastTouch = board_idle_ms() < 60000;
  mq.publish(t("helligkeit").c_str(), String(lastBright).c_str(), true);
  mq.publish(t("display").c_str(), lastDisp ? "ON" : "OFF", true);
  mq.publish(t("seite").c_str(), String(lastPage + 1).c_str(), true);
  mq.publish(t("bedienung").c_str(), lastTouch ? "ON" : "OFF", true);
  mq.publish(t("wlan").c_str(), String(WiFi.RSSI()).c_str(), true);
  mq.publish(t("ip").c_str(), net_ip().c_str(), true);
  mq.publish(t("firmware").c_str(), kw_version(), true);
  for (auto &g : gpios) mqtt_publish_gpio(g);
  lastState = millis();
}

static void onMessage(char *topic, byte *payload, unsigned int len) {
  String tp = topic;
  String v;
  for (unsigned i = 0; i < len; i++) v += (char)payload[i];
  for (auto &s : subs)
    if (topicMatch(s.topic, tp)) s.cb(tp, v);
  if (tp == "homeassistant/status") {
    if (v == "online") { announce(); mqtt_publish_state(); }
    return;
  }
  if (tp == base + "/befehl") {  // JSON wie das HA-Ereignis kirawt32_befehl
    JsonDocument d;
    if (!deserializeJson(d, v)) kw_command(d.as<JsonObjectConst>());
    return;
  }
  if (!tp.startsWith(base + "/") || !tp.endsWith("/set")) return;
  String obj = tp.substring(base.length() + 1, tp.length() - 4);
  if (obj == "helligkeit") {
    cfg.bright = constrain(v.toInt(), 5, 100);
    settings_save();
  } else if (obj == "display") {
    if (v == "ON") ui_wake(); else ui_sleep();
  } else if (obj == "seite") {
    ui_wake();
    ui_set_page(v.toInt() - 1);
  } else if (obj == "neustart") {
    ESP.restart();
  } else if (obj == "neu_laden") {
    layout_reload(true);
  } else if (obj == "update") {
    ota_check_now(true);
  } else if (obj.startsWith("gpio")) {
    int pin = obj.substring(4).toInt();
    int val = (v == "ON") ? 1 : (v == "OFF") ? 0 : v.toInt();
    gpio_set(pin, val);
  }
  mqtt_publish_state();
}

void mqtt_init() {
  uint64_t mac = ESP.getEfuseMac();
  char id[32];
  snprintf(id, sizeof(id), "kirawt32_%04x%08x", (uint16_t)(mac >> 32), (uint32_t)mac);
  devId = id;
  base = "kirawt32/" + cfg.panel;
  mq.setBufferSize(1536);
  mq.setKeepAlive(30);
  mq.setCallback(onMessage);
}

bool mqtt_ok() { return mq.connected(); }

void mqtt_loop() {
  if (!cfg.mqttOn || !cfg.mqttHost.length() || !net_ok()) return;
  if (!mq.connected()) {
    if (millis() - lastTry < 10000 && lastTry) return;
    lastTry = millis();
    mq.setServer(cfg.mqttHost.c_str(), cfg.mqttPort);
    String avail = base + "/status";
    bool ok = cfg.mqttUser.length()
                  ? mq.connect(devId.c_str(), cfg.mqttUser.c_str(), cfg.mqttPass.c_str(), avail.c_str(), 0, true, "offline")
                  : mq.connect(devId.c_str(), avail.c_str(), 0, true, "offline");
    if (!ok) {
      Serial.printf("MQTT: Verbindung fehlgeschlagen (%d)\n", mq.state());
      return;
    }
    Serial.println("MQTT verbunden");
    mq.publish(avail.c_str(), "online", true);
    announce();
    mq.subscribe((base + "/+/set").c_str());
    mq.subscribe("homeassistant/status");  // HA-Neustart -> neu anmelden
    mq.subscribe((base + "/befehl").c_str());
    for (auto &s : subs) mq.subscribe(s.topic.c_str());
    mqtt_publish_state();
  }
  mq.loop();
  // Änderungen sofort, sonst jede Minute
  bool touchNow = board_idle_ms() < 60000;
  if (ui_brightness() != lastBright || ui_current_page() != lastPage || (int)ui_display_on() != lastDisp ||
      (int)touchNow != lastTouch || millis() - lastState > 60000)
    mqtt_publish_state();
}
