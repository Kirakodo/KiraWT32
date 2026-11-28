// Zugriff über WLAN für die KeyLink-Seiten (HTTPS). Eine https-Seite darf das Panel nicht direkt per
// http ansprechen (Mixed Content). Deshalb öffnet sie http://<panel-ip>/ als kleines Brückenfenster:
// Die Brücke nimmt Befehle per postMessage nur von erlaubten Seiten an und reicht sie an /api weiter.
// Keine Einstellungsseite auf dem Gerät – die Bedienung bleibt auf den KeyLink-Karten.
#include "kw.h"
#include <WebServer.h>
#include <ESPmDNS.h>

static WebServer server(80);
static bool started = false;

static const char BRIDGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="de"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>KiraWT32 Verbindung</title>
<style>body{font-family:system-ui,sans-serif;background:#111;color:#eee;display:flex;align-items:center;justify-content:center;height:100vh;margin:0;text-align:center}
b{color:#4fc3f7}small{color:#999}</style></head>
<body><div><h2>KiraWT32 <b id="n"></b></h2><p id="s">Warte auf die KeyLink-Seite …</p>
<small>Dieses Fenster verbindet die KeyLink-Seite per WLAN mit dem Panel.<br>Offen lassen, solange du arbeitest.</small>
<p><button onclick="window.close()" style="margin-top:14px;padding:8px 18px;border:0;border-radius:6px;background:#e5484d;color:#fff;font-size:15px;cursor:pointer">Verbindung trennen</button></p></div>
<script>
const OK=[/^https:\/\/([a-z0-9-]+\.)?devsven\.de$/,/^https:\/\/kirakodo\.github\.io$/,/^http:\/\/(localhost|127\.0\.0\.1)(:\d+)?$/];
const s=document.getElementById('s');let zahl=0;
async function api(b){const r=await fetch('/api',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)});return r.json();}
addEventListener('message',async ev=>{
 if(!OK.some(r=>r.test(ev.origin)))return;
 const m=ev.data;if(!m||m.kw!=='befehl')return;
 let a;try{a={kw:'antwort',id:m.id,daten:await api(m.befehl)};}catch(e){a={kw:'antwort',id:m.id,fehler:String(e)};}
 ev.source.postMessage(a,ev.origin);
 s.textContent='Verbunden – '+(++zahl)+' Befehle übertragen';
});
api({cmd:'hallo'}).then(j=>{document.getElementById('n').textContent=j.panel||'';
 if(window.opener)window.opener.postMessage({kw:'bereit',panel:j.panel,fw:j.fw,zugriff:j.zugriff,kennwort:j.kennwort},'*');
 if(!j.zugriff)s.textContent='WLAN-Zugriff ist im Konfigurator ausgeschaltet.';});
setInterval(()=>{if(!window.opener||window.opener.closed)window.close();},2000);
</script></body></html>)HTML";

static void sendJson(int code, JsonDocument &d) {
  String s;
  serializeJson(d, s);
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", s);
}

static void onApi() {
  JsonDocument out;
  // Nur JSON (erzwingt Preflight bei fremden Seiten -> kein Zugriff ohne Brücke)
  if (!server.header("Content-Type").startsWith("application/json")) {
    out["typ"] = "fehler";
    out["text"] = "Nur JSON";
    sendJson(415, out);
    return;
  }
  JsonDocument in;
  if (deserializeJson(in, server.arg("plain"))) {
    out["typ"] = "fehler";
    out["text"] = "JSON fehlerhaft";
    sendJson(400, out);
    return;
  }
  String cmd = in["cmd"] | "";
  if (cmd == "hallo") {  // ohne Kennwort: nur Name und ob Zugriff möglich ist
    out["typ"] = "hallo";
    out["panel"] = cfg.panel;
    out["fw"] = kw_version();
    out["zugriff"] = cfg.webOn;
    out["kennwort"] = cfg.webPass.length() > 0;
    sendJson(200, out);
    return;
  }
  if (!cfg.webOn) {
    out["typ"] = "fehler";
    out["text"] = "WLAN-Zugriff ist ausgeschaltet (Konfigurator, per USB einschalten).";
    sendJson(403, out);
    return;
  }
  if (cfg.webPass.length() && cfg.webPass != String(in["kennwort"] | "")) {
    out["typ"] = "fehler";
    out["text"] = "Falsches WLAN-Kennwort";
    out["kennwort_falsch"] = true;
    sendJson(403, out);
    return;
  }
  kw_handle(in.as<JsonObjectConst>(), out);
  sendJson(200, out);
}

void web_init() {
  server.on("/", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/html; charset=utf-8", BRIDGE);
  });
  server.on("/api", HTTP_POST, onApi);
  server.onNotFound([]() { server.send(404, "text/plain", "KiraWT32"); });
  const char *hdr[] = {"Content-Type"};
  server.collectHeaders(hdr, 1);
}

void web_loop() {
  if (!started) {
    if (!net_ok()) return;
    server.begin();
    started = true;
    if (MDNS.begin(cfg.panel.c_str())) MDNS.addService("http", "tcp", 80);  // http://<panel>.local/
    Serial.printf("WLAN-Zugriff: http://%s/\n", net_ip().c_str());
  }
  server.handleClient();
}
