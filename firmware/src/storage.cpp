// Dateien im Panel-Speicher (LittleFS auf der "spiffs"-Partition): Designer-Layout und Bilder.
// Übertragung per USB in Base64-Stücken (Befehl "datei").
#include "kw.h"
#include <LittleFS.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "mbedtls/base64.h"

static bool mounted = false;

void fs_init() {
  mounted = LittleFS.begin(true);  // beim ersten Start formatieren
  if (!mounted) Serial.println("Speicher: LittleFS nicht verfügbar");
}

bool fs_ok() { return mounted; }

static bool validName(const String &n) {
  if (!n.startsWith("/") || n.length() < 2 || n.length() > 31) return false;
  for (size_t i = 1; i < n.length(); i++) {
    char c = n[i];
    if (!(isalnum(c) || c == '_' || c == '-' || c == '.')) return false;
  }
  return true;
}

bool fs_write_part(const String &name, int part, bool last, const char *b64, String &err) {
  if (!mounted) { err = "Speicher nicht verfügbar"; return false; }
  if (!validName(name)) { err = "Ungültiger Dateiname"; return false; }
  size_t inLen = strlen(b64), outLen = 0;
  uint8_t *buf = (uint8_t *)heap_caps_malloc(inLen * 3 / 4 + 4, MALLOC_CAP_SPIRAM);
  if (!buf) { err = "Kein Speicher"; return false; }
  if (mbedtls_base64_decode(buf, inLen * 3 / 4 + 4, &outLen, (const unsigned char *)b64, inLen) != 0) {
    heap_caps_free(buf);
    err = "Base64 fehlerhaft";
    return false;
  }
  String tmp = "/~tmp";
  File f = LittleFS.open(tmp, part == 0 ? "w" : "a");
  if (!f) { heap_caps_free(buf); err = "Datei kann nicht geschrieben werden"; return false; }
  size_t w = f.write(buf, outLen);
  f.close();
  heap_caps_free(buf);
  if (w != outLen) { err = "Speicher voll"; return false; }
  if (last) {
    LittleFS.remove(name);
    if (!LittleFS.rename(tmp, name)) { err = "Umbenennen fehlgeschlagen"; return false; }
  }
  return true;
}

bool fs_read(const String &name, String &out) {
  if (!mounted || !validName(name) || !LittleFS.exists(name)) return false;
  File f = LittleFS.open(name, "r");
  if (!f) return false;
  out = f.readString();
  f.close();
  return true;
}

bool fs_read_bin(const String &name, uint8_t **buf, size_t *len) {
  if (!mounted || !validName(name) || !LittleFS.exists(name)) return false;
  File f = LittleFS.open(name, "r");
  if (!f) return false;
  *len = f.size();
  *buf = (uint8_t *)heap_caps_malloc(*len + 1, MALLOC_CAP_SPIRAM);
  if (!*buf) { f.close(); return false; }
  f.read(*buf, *len);
  f.close();
  return true;
}

// Stück einer Datei als Base64 (für "Vom Panel laden")
bool fs_read_part(const String &name, size_t from, size_t len, String &b64, size_t &total) {
  if (!mounted || !validName(name) || !LittleFS.exists(name)) return false;
  File f = LittleFS.open(name, "r");
  if (!f) return false;
  total = f.size();
  if (from > total) from = total;
  len = min(len, total - from);
  uint8_t *buf = (uint8_t *)heap_caps_malloc(len + 1, MALLOC_CAP_SPIRAM);
  if (!buf) { f.close(); return false; }
  f.seek(from);
  f.read(buf, len);
  f.close();
  size_t olen = 0;
  size_t cap = (len + 2) / 3 * 4 + 4;
  char *o = (char *)heap_caps_malloc(cap, MALLOC_CAP_SPIRAM);
  if (!o) { heap_caps_free(buf); return false; }
  mbedtls_base64_encode((unsigned char *)o, cap, &olen, buf, len);
  o[olen] = 0;
  b64 = o;
  heap_caps_free(o);
  heap_caps_free(buf);
  return true;
}

bool fs_remove(const String &name) { return mounted && validName(name) && LittleFS.remove(name); }

void fs_info(JsonObject o) {
  o["ok"] = mounted;
  if (!mounted) return;
  o["gesamt"] = LittleFS.totalBytes();
  o["belegt"] = LittleFS.usedBytes();
  JsonArray a = o["dateien"].to<JsonArray>();
  File root = LittleFS.open("/");
  for (File f = root.openNextFile(); f; f = root.openNextFile()) {
    JsonObject x = a.add<JsonObject>();
    x["name"] = String("/") + f.name();
    x["groesse"] = f.size();
  }
}

// HTTP-Aufruf für Designer-Aktionen (kurzer Zeitlimit, https ohne Zertifikatsprüfung: lokale Geräte)
bool kw_http(const String &method, const String &url, const String &body) {
  if (!net_ok() || !url.startsWith("http")) return false;
  WiFiClient plain;
  WiFiClientSecure sec;
  sec.setInsecure();
  HTTPClient http;
  http.setTimeout(3000);
  http.setConnectTimeout(2000);
  bool ok = url.startsWith("https://") ? http.begin(sec, url) : http.begin(plain, url);
  if (!ok) return false;
  int code;
  if (method == "POST") {
    if (body.startsWith("{")) http.addHeader("Content-Type", "application/json");
    code = http.POST(body);
  } else if (method == "PUT") {
    code = http.PUT(body);
  } else {
    code = http.GET();
  }
  http.end();
  Serial.printf("HTTP %s %s -> %d\n", method.c_str(), url.c_str(), code);
  return code > 0 && code < 400;
}
