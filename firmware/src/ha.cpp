// Home Assistant: WebSocket-API (Zustände, Dienste, Ereignisse) + HTTP (Layout, Kamerabilder)
#include "kw.h"
#include "psram_alloc.h"
#include <HTTPClient.h>
#include <WebSocketsClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

Entity::Entity() : attr(SpiRamAllocator::instance()) {}

static WebSocketsClient ws;
static bool begun = false, authed = false, authFailed = false;
static uint32_t msgId = 1;
static uint32_t entSub = 0, evSub = 0;
static std::map<String, Entity *> store;
static std::map<String, std::vector<EntityCb>> watches;
static std::vector<EventCb> cmdCbs;
static std::map<uint32_t, ResultCb> pending;
struct EvSub { String type; uint32_t id; std::vector<EventCb> cbs; };
static std::vector<EvSub> evSubs;
static bool needResub = false;
// Abos mit eigenen Ereignissen (z. B. render_template): werden nach jedem Verbinden neu gesendet
struct HaStream { String cmd; EventCb cb; uint32_t id; };
static std::vector<HaStream> streams;
static String userName;

static uint32_t lastConnectTry = 0;

bool ha_parse_url(String &host, uint16_t &port, bool &ssl) {
  String u = cfg.haUrl;
  ssl = u.startsWith("https://");
  if (u.startsWith("https://")) u = u.substring(8);
  else if (u.startsWith("http://")) u = u.substring(7);
  int slash = u.indexOf('/');
  if (slash >= 0) u = u.substring(0, slash);
  int colon = u.lastIndexOf(':');
  port = ssl ? 443 : 8123;
  if (colon > 0) {
    port = u.substring(colon + 1).toInt();
    u = u.substring(0, colon);
  }
  host = u;
  return host.length() > 0;
}

static Entity *ent(const String &id) {
  auto it = store.find(id);
  if (it != store.end()) return it->second;
  Entity *e = new Entity();
  store[id] = e;
  return e;
}

static void notify(const String &id) {
  auto it = watches.find(id);
  if (it == watches.end()) return;
  Entity *e = ent(id);
  for (auto &cb : it->second) cb(id, *e);
}

static void sendJson(JsonDocument &d) {
  String s;
  serializeJson(d, s);
  ws.sendTXT(s);
}

static void sendStream(HaStream &st) {
  JsonDocument d(SpiRamAllocator::instance());
  if (deserializeJson(d, st.cmd)) return;
  st.id = msgId++;
  d["id"] = st.id;
  sendJson(d);
}

static void subscribe() {
  if (!authed) return;
  if (entSub) {
    JsonDocument u;
    u["id"] = msgId++;
    u["type"] = "unsubscribe_events";
    u["subscription"] = entSub;
    sendJson(u);
    entSub = 0;
  }
  JsonDocument d(SpiRamAllocator::instance());
  entSub = msgId++;
  d["id"] = entSub;
  d["type"] = "subscribe_entities";
  JsonArray ids = d["entity_ids"].to<JsonArray>();
  ids.add("sun.sun");
  for (auto &w : watches)
    if (w.first != "sun.sun") ids.add(w.first);
  sendJson(d);
  needResub = false;
}

static void onText(uint8_t *payload, size_t len) {
  JsonDocument d(SpiRamAllocator::instance());
  if (deserializeJson(d, (const char *)payload, len)) return;
  const char *type = d["type"] | "";
  if (!strcmp(type, "auth_required")) {
    JsonDocument a;
    a["type"] = "auth";
    a["access_token"] = cfg.haToken;
    sendJson(a);
  } else if (!strcmp(type, "auth_ok")) {
    authed = true;
    authFailed = false;
    log_i("HA verbunden");
    JsonDocument e;
    evSub = msgId++;
    e["id"] = evSub;
    e["type"] = "subscribe_events";
    e["event_type"] = "kirawt32_befehl";
    sendJson(e);
    for (auto &es : evSubs) {
      JsonDocument x;
      es.id = msgId++;
      x["id"] = es.id;
      x["type"] = "subscribe_events";
      x["event_type"] = es.type;
      sendJson(x);
    }
    subscribe();
    for (auto &st : streams) sendStream(st);
    JsonDocument u;
    u["type"] = "auth/current_user";
    ha_request(u, [](bool ok, JsonVariantConst r) { if (ok) userName = r["name"] | ""; });
  } else if (!strcmp(type, "auth_invalid")) {
    authed = false;
    authFailed = true;
    Serial.println("HA: Token ungültig");
    ws.disconnect();
  } else if (!strcmp(type, "event")) {
    uint32_t id = d["id"] | 0;
    JsonObjectConst ev = d["event"];
    bool handled = false;
    for (auto &st : streams)
      if (st.id && id == st.id) { st.cb(ev); handled = true; break; }
    if (!handled)
    for (auto &es : evSubs)
      if (es.id && id == es.id) {
        JsonObjectConst data = ev["data"];
        for (auto &cb : es.cbs) cb(data);
        handled = true;
      }
    if (handled) {
    } else if (id == evSub) {
      JsonObjectConst data = ev["data"];
      for (auto &cb : cmdCbs) cb(data);
    } else if (id == entSub) {
      for (JsonPairConst p : ev["a"].as<JsonObjectConst>()) {
        String eid = p.key().c_str();
        Entity *e = ent(eid);
        e->state = p.value()["s"] | "";
        e->attr.clear();
        e->attr.set(p.value()["a"]);
        e->valid = true;
        notify(eid);
      }
      for (JsonPairConst p : ev["c"].as<JsonObjectConst>()) {
        String eid = p.key().c_str();
        Entity *e = ent(eid);
        JsonObjectConst plus = p.value()["+"];
        if (plus["s"].is<const char *>()) e->state = plus["s"].as<const char *>();
        for (JsonPairConst a : plus["a"].as<JsonObjectConst>()) e->attr[a.key()] = a.value();
        for (JsonVariantConst k : p.value()["-"]["a"].as<JsonArrayConst>()) e->attr.remove(k.as<const char *>());
        e->valid = true;
        notify(eid);
      }
      for (JsonVariantConst r : ev["r"].as<JsonArrayConst>()) {
        String eid = r.as<const char *>();
        Entity *e = ent(eid);
        e->valid = false;
        e->state = "unavailable";
        notify(eid);
      }
    }
  } else if (!strcmp(type, "result")) {
    uint32_t id = d["id"] | 0;
    auto it = pending.find(id);
    if (it != pending.end()) {
      ResultCb cb = it->second;
      pending.erase(it);
      cb(d["success"] | false, d["success"] | false ? d["result"] : d["error"]);
      return;
    }
    if (!(d["success"] | true)) {
      Serial.printf("HA Fehler: %s\n", (const char *)(d["error"]["message"] | "?"));
    }
  }
}

static void wsEvent(WStype_t t, uint8_t *payload, size_t len) {
  switch (t) {
    case WStype_DISCONNECTED:
      if (authed) Serial.println("HA getrennt");
      authed = false;
      entSub = evSub = 0;
      for (auto &es : evSubs) es.id = 0;
      for (auto &st : streams) st.id = 0;
      for (auto &p : pending) {
        JsonDocument e;
        e["message"] = "Verbindung getrennt";
        p.second(false, e.as<JsonVariantConst>());
      }
      pending.clear();
      break;
    case WStype_CONNECTED:
      break;
    case WStype_TEXT:
      onText(payload, len);
      break;
    default:
      break;
  }
}

void ha_init() {}

void ha_loop() {
  if (kw_standard() || !net_ok() || cfg.haUrl.length() == 0 || cfg.haToken.length() == 0) return;
  if (!begun) {
    if (millis() - lastConnectTry < 3000 && lastConnectTry) return;
    lastConnectTry = millis();
    String host;
    uint16_t port;
    bool ssl;
    if (!ha_parse_url(host, port, ssl)) return;
    if (ssl) ws.beginSslWithCA(host.c_str(), port, "/api/websocket", KW_ROOT_CA, "");
    else ws.begin(host.c_str(), port, "/api/websocket", "");
    ws.onEvent(wsEvent);
    ws.setReconnectInterval(5000);
    ws.enableHeartbeat(20000, 5000, 2);
    begun = true;
  }
  ws.loop();
  if (authed && needResub) subscribe();
}

bool ha_ok() { return authed; }
bool ha_auth_failed() { return authFailed; }

const Entity *ha_get(const String &id) {
  auto it = store.find(id);
  return it == store.end() ? nullptr : it->second;
}

void ha_watch(const String &id, EntityCb cb) {
  watches[id].push_back(cb);
  needResub = true;
  // Sofort mit bekanntem Zustand aufrufen
  auto it = store.find(id);
  if (it != store.end() && it->second->valid) cb(id, *it->second);
}

void ha_clear_watches() {
  watches.clear();
  for (auto &st : streams)
    if (authed && st.id) {
      JsonDocument u;
      u["id"] = msgId++;
      u["type"] = "unsubscribe_events";
      u["subscription"] = st.id;
      sendJson(u);
    }
  streams.clear();
  needResub = true;
}

void ha_resubscribe() { needResub = true; }

void ha_on_command(EventCb cb) { cmdCbs.push_back(cb); }

void ha_on_event(const char *eventType, EventCb cb) {
  for (auto &es : evSubs)
    if (es.type == eventType) { es.cbs.push_back(cb); return; }
  evSubs.push_back({eventType, 0, {cb}});
}

void ha_request(JsonDocument &cmd, ResultCb cb) {
  if (!authed) {
    JsonDocument e;
    e["message"] = "Nicht mit Home Assistant verbunden";
    cb(false, e.as<JsonVariantConst>());
    return;
  }
  uint32_t id = msgId++;
  cmd["id"] = id;
  pending[id] = cb;
  sendJson(cmd);
}

void ha_fire(const char *eventType, JsonObjectConst data) {
  if (!authed) return;
  JsonDocument d;
  d["id"] = msgId++;
  d["type"] = "fire_event";
  d["event_type"] = eventType;
  d["event_data"] = data;
  sendJson(d);
}

void ha_call(const String &domain, const String &service, const String &entity, JsonObjectConst data) {
  if (!authed) return;
  JsonDocument d;
  d["id"] = msgId++;
  d["type"] = "call_service";
  d["domain"] = domain;
  d["service"] = service;
  if (!data.isNull()) d["service_data"] = data;
  if (entity.length()) d["target"]["entity_id"] = entity;
  sendJson(d);
}

// HTTP-GET gegen HA mit Token. Entweder Text (body) oder Binärdaten (bin, im PSRAM; Aufrufer gibt frei).
bool ha_http_get(const String &path, String *body, uint8_t **bin, size_t *binLen, int *status) {
  if (!net_ok() || !cfg.haUrl.length()) return false;
  String host;
  uint16_t port;
  bool ssl;
  if (!ha_parse_url(host, port, ssl)) return false;
  // path: "/api/…" (bei HA), ":10000/…" (anderer Port am HA-Rechner, z. B. Puppet) oder ganze http(s)-Adresse
  String url;
  bool own = true;
  if (path.startsWith("http://") || path.startsWith("https://")) {
    url = path;
    own = path.startsWith(cfg.haUrl + "/");
    ssl = path.startsWith("https://");
  } else if (path.startsWith(":")) {
    url = "http://" + host + path;
    own = false;
    ssl = false;
  } else {
    url = cfg.haUrl + path;
  }
  WiFiClient plain;
  WiFiClientSecure sec;
  if (ssl) sec.setCACert(KW_ROOT_CA);
  HTTPClient http;
  http.setTimeout(own ? 8000 : 20000);  // Screenshot-Dienste brauchen länger
  http.setConnectTimeout(4000);
  if (!http.begin(ssl ? (WiFiClient &)sec : plain, url)) return false;
  if (own) http.addHeader("Authorization", "Bearer " + cfg.haToken);  // Token nur an HA selbst
  int code = http.GET();
  if (status) *status = code;
  if (code != 200) {
    http.end();
    return false;
  }
  if (body) {
    *body = http.getString();
  } else if (bin) {
    int size = http.getSize();
    size_t cap = size > 0 ? size : 64 * 1024;
    const size_t maxLen = 768 * 1024;
    if (cap > maxLen) { http.end(); return false; }
    uint8_t *buf = (uint8_t *)heap_caps_malloc(cap, MALLOC_CAP_SPIRAM);
    size_t n = 0;
    WiFiClient *s = http.getStreamPtr();
    uint32_t t0 = millis();
    while (buf && http.connected() && (size < 0 || n < (size_t)size) && millis() - t0 < 10000) {
      size_t avail = s->available();
      if (!avail) { delay(2); continue; }
      if (n + avail > cap) {
        if (cap >= maxLen) break;
        cap = min(cap * 2, maxLen);
        buf = (uint8_t *)heap_caps_realloc(buf, cap, MALLOC_CAP_SPIRAM);
        if (!buf) break;
      }
      n += s->readBytes(buf + n, min(avail, cap - n));
    }
    http.end();
    if (!buf || n == 0) { if (buf) heap_caps_free(buf); return false; }
    *bin = buf;
    *binLen = n;
    return true;
  }
  http.end();
  return true;
}

void ha_stream(JsonDocument &cmd, EventCb cb) {
  HaStream st;
  serializeJson(cmd, st.cmd);
  st.cb = cb;
  st.id = 0;
  streams.push_back(st);
  if (authed) sendStream(streams.back());
}

const String &ha_user_name() { return userName; }
