// HTTP im Hintergrund (eigener Task auf Kern 0): Designer-Aktionen und Statusabfragen blockieren die Oberfläche nicht.
// Ergebnisse werden in http_loop() im Haupt-Task an die Rückrufe gegeben.
#include "kw.h"
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <deque>

struct HReq {
  uint32_t id;
  String method, url, body, headers;
  int code = 0;
  String resp;
};
static std::deque<HReq *> todo, done;
static std::map<uint32_t, HttpCb> cbs;
static SemaphoreHandle_t mtx = nullptr, wake = nullptr;
static uint32_t nextId = 1;
static const size_t MAX_ANTWORT = 24 * 1024;

// Synchron (auch für den Befehl "http" aus Designer/Assistenten)
int kw_http_body(const String &method, const String &url, const String &body, String *resp, const String &headers) {
  if (!net_ok() || !url.startsWith("http")) return -1;
  WiFiClient plain;
  WiFiClientSecure sec;
  sec.setInsecure();
  HTTPClient http;
  http.setTimeout(4000);
  http.setConnectTimeout(2500);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  bool ok = url.startsWith("https://") ? http.begin(sec, url) : http.begin(plain, url);
  if (!ok) return -1;
  bool ctSet = false;
  // zusätzliche Kopfzeilen: "Name: Wert" je Zeile
  int s = 0;
  while (s < (int)headers.length()) {
    int e = headers.indexOf('\n', s);
    if (e < 0) e = headers.length();
    String l = headers.substring(s, e);
    int c = l.indexOf(':');
    if (c > 0) {
      String k = l.substring(0, c), v = l.substring(c + 1);
      k.trim(); v.trim();
      if (k.equalsIgnoreCase("Content-Type")) ctSet = true;
      http.addHeader(k, v);
    }
    s = e + 1;
  }
  if (!ctSet && (body.startsWith("{") || body.startsWith("["))) http.addHeader("Content-Type", "application/json");
  int code;
  if (method == "GET") code = http.GET();
  else code = http.sendRequest(method.c_str(), body);
  if (resp && code > 0) {
    int len = http.getSize();
    if (len < 0 || len <= (int)MAX_ANTWORT) *resp = http.getString();
    if (resp->length() > MAX_ANTWORT) *resp = resp->substring(0, MAX_ANTWORT);
  }
  http.end();
  Serial.printf("HTTP %s %s -> %d\n", method.c_str(), url.c_str(), code);
  return code;
}

bool kw_http(const String &method, const String &url, const String &body) {
  int c = kw_http_body(method, url, body, nullptr, "");
  return c > 0 && c < 400;
}

static void worker(void *) {
  for (;;) {
    xSemaphoreTake(wake, pdMS_TO_TICKS(1000));
    for (;;) {
      HReq *r = nullptr;
      xSemaphoreTake(mtx, portMAX_DELAY);
      if (!todo.empty()) { r = todo.front(); todo.pop_front(); }
      xSemaphoreGive(mtx);
      if (!r) break;
      r->code = kw_http_body(r->method, r->url, r->body, &r->resp, r->headers);
      xSemaphoreTake(mtx, portMAX_DELAY);
      done.push_back(r);
      xSemaphoreGive(mtx);
    }
  }
}

void http_init() {
  mtx = xSemaphoreCreateMutex();
  wake = xSemaphoreCreateBinary();
  xTaskCreatePinnedToCore(worker, "kw_http", 12288, nullptr, 1, nullptr, 0);
}

bool http_async(const String &method, const String &url, const String &body, HttpCb cb, const String &headers) {
  if (!mtx) return false;
  xSemaphoreTake(mtx, portMAX_DELAY);
  bool voll = todo.size() >= 16;
  if (!voll) {
    HReq *r = new HReq();
    r->id = nextId++;
    r->method = method;
    r->url = url;
    r->body = body;
    r->headers = headers;
    if (cb) cbs[r->id] = cb;
    todo.push_back(r);
  }
  xSemaphoreGive(mtx);
  if (voll) return false;
  xSemaphoreGive(wake);
  return true;
}

int http_pending() {
  if (!mtx) return 0;
  xSemaphoreTake(mtx, portMAX_DELAY);
  int n = todo.size();
  xSemaphoreGive(mtx);
  return n;
}

void http_loop() {
  if (!mtx) return;
  for (int i = 0; i < 4; i++) {
    HReq *r = nullptr;
    xSemaphoreTake(mtx, portMAX_DELAY);
    if (!done.empty()) { r = done.front(); done.pop_front(); }
    xSemaphoreGive(mtx);
    if (!r) return;
    auto it = cbs.find(r->id);
    if (it != cbs.end()) {
      HttpCb cb = it->second;
      cbs.erase(it);
      cb(r->code, r->resp);
    }
    delete r;
  }
}
