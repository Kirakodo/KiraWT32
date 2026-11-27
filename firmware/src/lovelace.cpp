// Normale Home-Assistant-Dashboards (Lovelace-Konfiguration) in das interne Layout umwandeln.
// Unterstützte Karten: tile, button, entity, light, sensor, gauge, entities, glance, thermostat,
// media-control, picture-entity/-glance (Kamera), alarm-panel, weather-forecast, markdown, heading,
// clock, vertical-/horizontal-stack, grid, conditional. Unbekannte Karten werden übersprungen.
#include "kw.h"

static const char *iconFromMdi(const char *mdi) {
  if (!mdi || strncmp(mdi, "mdi:", 4)) return nullptr;
  String m = mdi + 4;
  struct M { const char *k, *n; };
  static const M map[] = {{"lightbulb", "licht"}, {"lamp", "licht"}, {"ceiling-light", "licht"}, {"led", "licht"},
                          {"power-plug", "steckdose"}, {"power-socket", "steckdose"}, {"fan", "ventilator"},
                          {"thermometer", "temperatur"}, {"water", "feuchte"}, {"humidity", "feuchte"},
                          {"weather-sunny", "sonne"}, {"moon", "mond"}, {"cloud", "wolke"}, {"home", "haus"},
                          {"house", "haus"}, {"fire", "feuer"}, {"radiator", "heizung"}, {"lock", "schloss"},
                          {"shield", "schild"}, {"cctv", "kamera"}, {"camera", "kamera"}, {"television", "video"},
                          {"music", "musik"}, {"speaker", "musik"}, {"play", "musik"}, {"bell", "glocke"},
                          {"flash", "energie"}, {"lightning", "energie"}, {"snowflake", "schnee"}, {"blinds", "rollo"},
                          {"shutter", "rollo"}, {"curtains", "rollo"}, {"alert", "warnung"}, {"wifi", "wlan"},
                          {"cog", "zahnrad"}, {"palette", "farbe"}, {"weather-windy", "wind"}, {"weather-rainy", "regen"},
                          {"power", "schalter"}, {"toggle", "schalter"}, {"information", "info"}};
  for (auto &x : map)
    if (m.indexOf(x.k) >= 0) return x.n;
  return nullptr;
}

static void copyCommon(JsonVariantConst c, JsonObject e) {
  if (c["entity"].is<const char *>()) e["entity"] = c["entity"];
  if (c["name"].is<const char *>()) e["name"] = c["name"];
  const char *ic = iconFromMdi(c["icon"] | "");
  if (ic) e["icon"] = ic;
}

static void addText(JsonArray els, const String &text, int size, int cols) {
  if (!text.length()) return;
  JsonObject e = els.add<JsonObject>();
  e["typ"] = "text";
  e["text"] = text;
  e["groesse"] = size;
  e["breite"] = cols;
  e["hoehe"] = text.length() > 60 ? 2 : 1;
}

// Markdown grob in Klartext (Überschriften, Fettdruck, Vorlagen entfernen)
static String plainMarkdown(String s) {
  int a;
  while ((a = s.indexOf("{{")) >= 0) {
    int b = s.indexOf("}}", a);
    if (b < 0) break;
    s.remove(a, b - a + 2);
  }
  while ((a = s.indexOf("{%")) >= 0) {
    int b = s.indexOf("%}", a);
    if (b < 0) break;
    s.remove(a, b - a + 2);
  }
  s.replace("**", "");
  s.replace("__", "");
  s.replace("### ", "");
  s.replace("## ", "");
  s.replace("# ", "");
  s.replace("<br>", "\n");
  s.trim();
  return s;
}

static void addEntity(JsonArray els, JsonVariantConst item) {
  JsonObject e = els.add<JsonObject>();
  if (item.is<const char *>()) {
    e["entity"] = item.as<const char *>();
  } else {
    copyCommon(item, e);
  }
  if (!e["entity"].is<const char *>()) els.remove(els.size() - 1);
}

static void addCard(JsonVariantConst c, JsonArray els, int cols, int depth) {
  if (depth > 6 || !c.is<JsonObjectConst>()) return;
  String type = c["type"] | "";
  if (type.startsWith("custom:")) return;

  if (type == "vertical-stack" || type == "horizontal-stack" || type == "grid") {
    addText(els, c["title"] | "", 20, cols);
    for (JsonVariantConst x : c["cards"].as<JsonArrayConst>()) addCard(x, els, cols, depth + 1);
  } else if (type == "conditional") {
    addCard(c["card"], els, cols, depth + 1);
  } else if (type == "entities" || type == "glance") {
    addText(els, c["title"] | "", 20, cols);
    for (JsonVariantConst it : c["entities"].as<JsonArrayConst>()) {
      if (it.is<JsonObjectConst>() && it["type"].is<const char *>()) {
        String t = it["type"] | "";
        if (t == "section") addText(els, it["label"] | "", 14, cols);
        continue;  // Trenner, Knöpfe, Links usw. überspringen
      }
      addEntity(els, it);
    }
  } else if (type == "heading") {
    addText(els, c["heading"] | (c["title"] | ""), (String(c["heading_style"] | "title") == "subtitle") ? 14 : 20, cols);
  } else if (type == "markdown") {
    addText(els, plainMarkdown(c["content"] | ""), 14, cols);
  } else if (type == "clock") {
    JsonObject e = els.add<JsonObject>();
    e["typ"] = "uhr";
    e["breite"] = cols;
    e["hoehe"] = 2;
  } else if (type == "thermostat" || type == "humidifier") {
    JsonObject e = els.add<JsonObject>();
    copyCommon(c, e);
    e["typ"] = type == "thermostat" ? "thermostat" : "schalter";
    e["breite"] = cols;
    e["hoehe"] = type == "thermostat" ? 2 : 1;
  } else if (type == "media-control") {
    JsonObject e = els.add<JsonObject>();
    copyCommon(c, e);
    e["typ"] = "media";
    e["breite"] = cols;
    e["hoehe"] = 2;
  } else if (type == "picture-entity" || type == "picture-glance") {
    String cam = c["camera_image"] | "";
    String ent = c["entity"] | "";
    if (!cam.length() && ent.startsWith("camera.")) cam = ent;
    if (cam.length()) {
      JsonObject e = els.add<JsonObject>();
      e["typ"] = "kamera";
      e["entity"] = cam;
      if (c["name"].is<const char *>()) e["name"] = c["name"];
      else if (c["title"].is<const char *>()) e["name"] = c["title"];
      e["breite"] = cols;
      e["hoehe"] = 2;
    }
    if (type == "picture-glance")
      for (JsonVariantConst it : c["entities"].as<JsonArrayConst>()) addEntity(els, it);
  } else if (type == "alarm-panel") {
    JsonObject e = els.add<JsonObject>();
    copyCommon(c, e);
    e["typ"] = "alarm";
    e["breite"] = cols;
  } else if (type == "weather-forecast") {
    JsonObject e = els.add<JsonObject>();
    copyCommon(c, e);
    e["typ"] = "wetter";
    e["breite"] = cols;
  } else if (type == "history-graph" || type == "statistics-graph" || type == "sensor" || type == "gauge") {
    if (c["entity"].is<const char *>()) {
      JsonObject e = els.add<JsonObject>();
      copyCommon(c, e);
      e["typ"] = "sensor";
    }
    for (JsonVariantConst it : c["entities"].as<JsonArrayConst>()) {
      JsonObject e = els.add<JsonObject>();
      if (it.is<const char *>()) e["entity"] = it.as<const char *>();
      else copyCommon(it, e);
      e["typ"] = "sensor";
    }
  } else if (type == "tile" || type == "button" || type == "entity" || type == "light" || type == "entity-button") {
    JsonObject e = els.add<JsonObject>();
    copyCommon(c, e);
    if (type == "light") e["typ"] = "licht";
    // Button mit Aktion statt Entity -> beliebiger Dienst
    JsonVariantConst ta = c["tap_action"];
    String act = ta["action"] | "";
    if ((act == "perform-action" || act == "call-service") && (ta["perform_action"].is<const char *>() || ta["service"].is<const char *>())) {
      e["typ"] = "taste";
      e["dienst"] = ta["perform_action"] | (ta["service"] | "");
      if (ta["data"].is<JsonObjectConst>()) e["daten"] = ta["data"];
      else if (ta["service_data"].is<JsonObjectConst>()) e["daten"] = ta["service_data"];
      if (ta["target"]["entity_id"].is<const char *>()) e["entity"] = ta["target"]["entity_id"];
      if (!e["icon"].is<const char *>()) e["icon"] = "szene";
    } else if (act == "navigate" && !e["entity"].is<const char *>()) {
      els.remove(els.size() - 1);  // Navigation innerhalb von HA gibt es auf dem Panel nicht
      return;
    }
    if (!e["entity"].is<const char *>() && !e["dienst"].is<const char *>()) els.remove(els.size() - 1);
  }
  // Alles andere (Karten, Verlauf, Kalender, eigene Karten …) wird übersprungen
}

bool lovelace_convert(JsonVariantConst cfgv, JsonDocument &out, String &err) {
  out.clear();
  if (cfgv["strategy"].is<JsonObjectConst>()) {
    err = "Dieses Dashboard wird von HA automatisch erstellt.\nBitte in HA: Dashboard bearbeiten → „Kontrolle übernehmen“.";
    return false;
  }
  int cols = cfg.cols ? cfg.cols : (board_width() >= 440 ? 3 : 2);
  JsonArray seiten = out["seiten"].to<JsonArray>();
  int n = 0;
  for (JsonVariantConst v : cfgv["views"].as<JsonArrayConst>()) {
    n++;
    if (v["subview"] | false) continue;
    JsonObject s = seiten.add<JsonObject>();
    String t = v["title"] | "";
    if (!t.length()) t = String("Seite ") + n;
    s["titel"] = t;
    JsonArray els = s["elemente"].to<JsonArray>();
    // Kopfzeile einer Abschnitte-Ansicht (z. B. Markdown „Hallo …“)
    if (v["header"]["card"].is<JsonObjectConst>()) addCard(v["header"]["card"], els, cols, 0);
    for (JsonVariantConst c : v["cards"].as<JsonArrayConst>()) addCard(c, els, cols, 0);
    for (JsonVariantConst sec : v["sections"].as<JsonArrayConst>()) {
      addText(els, sec["title"] | "", 20, cols);
      for (JsonVariantConst c : sec["cards"].as<JsonArrayConst>()) addCard(c, els, cols, 0);
    }
    for (JsonVariantConst b : v["badges"].as<JsonArrayConst>()) {
      JsonObject e = els.add<JsonObject>();
      if (b.is<const char *>()) e["entity"] = b.as<const char *>();
      else copyCommon(b, e);
      if (!e["entity"].is<const char *>()) els.remove(els.size() - 1);
      else e["typ"] = "sensor";
    }
    if (!els.size())
      addText(els, "Auf dieser Seite gibt es noch keine Karten, die das Panel anzeigen kann.\nIn HA z. B. Kachel-, Schaltflächen- oder Entitäten-Karten hinzufügen.", 20, cols);
  }
  if (!seiten.size()) {
    err = "Das Dashboard hat keine Ansichten.";
    return false;
  }
  return true;
}
