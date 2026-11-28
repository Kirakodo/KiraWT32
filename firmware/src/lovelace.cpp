// Normale Home-Assistant-Dashboards (Lovelace-Konfiguration) in das interne Layout umwandeln.
// Alle Standardkarten von HA; Markdown-Vorlagen rendert HA (render_template), Graphen kommen aus
// Verlauf/Statistik. Eigene (HACS-)Karten brauchen einen Browser: davon werden enthaltene Karten
// bzw. Entitäten als Kacheln gezeigt.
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

// Markdown grob in Klartext (Überschriften, Fettdruck, Links, HTML)
String md_plain(String s) {
  int a;
  // Links [Text](Adresse) -> Text
  while ((a = s.indexOf("](")) >= 0) {
    int o = s.lastIndexOf('[', a), e = s.indexOf(')', a);
    if (o < 0 || e < 0) break;
    s = s.substring(0, o) + s.substring(o + 1, a) + s.substring(e + 1);
  }
  s.replace("<br>", "\n");
  s.replace("<br/>", "\n");
  s.replace("<br />", "\n");
  // HTML-Tags entfernen (z. B. <ha-icon>, <center>, <b>)
  while ((a = s.indexOf('<')) >= 0) {
    int e = s.indexOf('>', a);
    if (e < 0) break;
    s.remove(a, e - a + 1);
  }
  s.replace("&nbsp;", " ");
  s.replace("**", "");
  s.replace("__", "");
  s.replace("\n- ", "\n• ");
  s.replace("\n* ", "\n• ");
  if (s.startsWith("- ") || s.startsWith("* ")) s = "• " + s.substring(2);
  for (const char *h : {"#### ", "### ", "## ", "# "}) s.replace(h, "");
  s.replace("---", "");
  s.trim();
  return s;
}

static String stripTemplates(String s) {
  int a;
  for (const char *o : {"{{", "{%", "{#"}) {
    String cl = String(o[1] == '{' ? "}}" : o[1] == '%' ? "%}" : "#}");
    while ((a = s.indexOf(o)) >= 0) {
      int b = s.indexOf(cl, a);
      if (b < 0) break;
      s.remove(a, b - a + 2);
    }
  }
  return s;
}

// Pfade der Ansichten (für Navigation per tap_action) und Panelbreite in Spalten
static std::vector<String> viewPaths;
static String dashPath;
static String curView;  // Pfad (oder Nummer) der Ansicht, die gerade umgewandelt wird

static int viewIndex(String nav) {
  // "/dashboard/pfad" oder "/dashboard/2" oder "pfad"
  if (nav.startsWith("/")) {
    int p = nav.indexOf('/', 1);
    String dash = p > 0 ? nav.substring(1, p) : nav.substring(1);
    if (dash != dashPath && dash != "lovelace") return -1;
    nav = p > 0 ? nav.substring(p + 1) : "";
  }
  if (!nav.length()) return 0;
  for (size_t i = 0; i < viewPaths.size(); i++)
    if (viewPaths[i] == nav) return i;
  if (isdigit(nav[0])) return nav.toInt();
  return -1;
}

static JsonObject addEl(JsonArray els, JsonVariantConst c, const char *typ, int breite, int hoehe) {
  JsonObject e = els.add<JsonObject>();
  if (c.is<JsonObjectConst>()) copyCommon(c, e);
  else if (c.is<const char *>()) e["entity"] = c.as<const char *>();
  if (typ) e["typ"] = typ;
  if (breite) e["breite"] = breite;
  if (hoehe) e["hoehe"] = hoehe;
  return e;
}

static void addEntity(JsonArray els, JsonVariantConst item) {
  JsonObject e = addEl(els, item, nullptr, 0, 0);
  if (!e["entity"].is<const char *>()) els.remove(els.size() - 1);
}

// tap_action einer Karte auf ein Element übertragen
static void applyTap(JsonObject e, JsonVariantConst ta) {
  String act = ta["action"] | "";
  if ((act == "perform-action" || act == "call-service") && (ta["perform_action"].is<const char *>() || ta["service"].is<const char *>())) {
    e["typ"] = "taste";
    e["dienst"] = ta["perform_action"] | (ta["service"] | "");
    if (ta["data"].is<JsonObjectConst>()) e["daten"] = ta["data"];
    else if (ta["service_data"].is<JsonObjectConst>()) e["daten"] = ta["service_data"];
    JsonVariantConst te = ta["target"]["entity_id"];
    if (te.is<const char *>()) e["entity"] = te;
    else if (te.is<JsonArrayConst>() && te[0].is<const char *>()) e["entity"] = te[0];
    if (!e["icon"].is<const char *>()) e["icon"] = "szene";
  } else if (act == "navigate") {
    int idx = viewIndex(ta["navigation_path"] | "");
    if (idx >= 0) {
      e["typ"] = "seite";
      e["ziel"] = idx;
    }
  } else if (act == "none") {
    e["aktion"] = "keine";
  }
}

// Alle Entitäten einer unbekannten (z. B. eigenen/HACS-) Karte einsammeln
static int collectEntities(JsonVariantConst c, JsonArray els, int depth) {
  if (depth > 6) return 0;
  int n = 0;
  if (c.is<JsonObjectConst>()) {
    for (JsonPairConst kv : c.as<JsonObjectConst>()) {
      String k = kv.key().c_str();
      JsonVariantConst v = kv.value();
      if (k == "entity" && v.is<const char *>() && String(v.as<const char *>()).indexOf('.') > 0) {
        JsonObject e = addEl(els, c, nullptr, 0, 0);
        e["entity"] = v;
        n++;
      } else if (k == "entities" && v.is<JsonArrayConst>()) {
        for (JsonVariantConst it : v.as<JsonArrayConst>()) {
          size_t before = els.size();
          addEntity(els, it);
          n += els.size() - before;
        }
      } else if (k != "tap_action" && k != "hold_action" && k != "double_tap_action" && (v.is<JsonObjectConst>() || v.is<JsonArrayConst>())) {
        n += collectEntities(v, els, depth + 1);
      }
    }
  } else if (c.is<JsonArrayConst>()) {
    for (JsonVariantConst x : c.as<JsonArrayConst>()) n += collectEntities(x, els, depth + 1);
  }
  return n;
}

static void addCard(JsonVariantConst c, JsonArray els, int cols, int depth);

// Bedingungen (conditional, visibility, entity-filter) an neu hinzugefügte Elemente hängen
static void addConditions(JsonArray els, size_t from, JsonArrayConst conds) {
  if (conds.isNull() || !conds.size()) return;
  for (size_t i = from; i < els.size(); i++) {
    JsonArray b = els[i]["bedingungen"].is<JsonArray>() ? els[i]["bedingungen"].as<JsonArray>() : els[i]["bedingungen"].to<JsonArray>();
    for (JsonVariantConst c : conds) {
      String ct = c["condition"] | "state";
      if (ct == "and") { for (JsonVariantConst x : c["conditions"].as<JsonArrayConst>()) b.add(x); continue; }
      if (ct != "state" && ct != "numeric_state") continue;  // Bildschirm/Benutzer/oder: auf dem Panel immer erfüllt
      b.add(c);
    }
    if (!b.size()) els[i].remove("bedingungen");
  }
}

// Breite aus dem Abschnitte-Raster (12 Spalten) bzw. alten layout_options (4 Spalten)
static void applyGrid(JsonVariantConst c, JsonArray els, size_t from, int cols) {
  if (els.size() != from + 1) return;
  JsonVariantConst gc = c["grid_options"]["columns"];
  float frac = 0;
  if (gc.is<const char *>() && String(gc.as<const char *>()) == "full") frac = 1;
  else if (gc.is<int>()) frac = gc.as<int>() / 12.0f;
  else if (c["layout_options"]["grid_columns"].is<int>()) frac = c["layout_options"]["grid_columns"].as<int>() / 4.0f;
  else if (String(c["layout_options"]["grid_columns"] | "") == "full") frac = 1;
  if (frac <= 0) return;
  int b = constrain((int)lroundf(frac * cols), 1, cols);
  els[from]["breite"] = b;
}

static void addCardInner(JsonVariantConst c, JsonArray els, int cols, int depth) {
  String type = c["type"] | "";
  String title = c["title"] | "";

  if (type == "vertical-stack" || type == "horizontal-stack" || type == "grid") {
    addText(els, title, 20, cols);
    JsonArrayConst kids = c["cards"];
    int per = type == "horizontal-stack" ? max(1, cols / max(1, (int)kids.size()))
            : type == "grid" ? max(1, cols / max(1, (int)(c["columns"] | 3))) : 0;
    for (JsonVariantConst x : kids) {
      size_t from = els.size();
      addCard(x, els, cols, depth + 1);
      if (per && els.size() == from + 1 && !(els[from]["typ"] == "text")) els[from]["breite"] = per;
    }
  } else if (type == "conditional") {
    size_t from = els.size();
    addCard(c["card"], els, cols, depth + 1);
    addConditions(els, from, c["conditions"]);
  } else if (type == "entity-filter") {
    // Entitäten nur zeigen, wenn ihr Zustand passt
    for (JsonVariantConst it : c["entities"].as<JsonArrayConst>()) {
      size_t from = els.size();
      addEntity(els, it);
      if (els.size() == from) continue;
      JsonDocument cd;
      JsonArray ca = cd.to<JsonArray>();
      JsonVariantConst sf = it["state_filter"].isNull() ? c["state_filter"] : it["state_filter"];
      JsonObject k = ca.add<JsonObject>();
      k["entity"] = els[from]["entity"];
      JsonArray st = k["state"].to<JsonArray>();
      for (JsonVariantConst f : sf.as<JsonArrayConst>()) if (f.is<const char *>() || f.is<float>()) st.add(f.as<String>());
      if (st.size()) addConditions(els, from, ca);
    }
  } else if (type == "entities" || type == "glance") {
    addText(els, title, 20, cols);
    for (JsonVariantConst it : c["entities"].as<JsonArrayConst>()) {
      if (it.is<JsonObjectConst>() && it["type"].is<const char *>()) {
        String t = it["type"] | "";
        if (t == "section") addText(els, it["label"] | "", 14, cols);
        else if (t == "button" || t == "call-service" || t == "perform-action") {
          JsonObject e = addEl(els, it, "taste", 0, 0);
          if (it["name"].is<const char *>()) e["name"] = it["name"];
          applyTap(e, it["tap_action"].isNull() ? it : it["tap_action"]);
          if (!e["dienst"].is<const char *>()) els.remove(els.size() - 1);
        } else if (t == "attribute" && it["entity"].is<const char *>()) {
          JsonObject e = addEl(els, it, "sensor", 0, 0);
          e["attribut"] = it["attribute"];
        } else if (t == "conditional") {
          size_t from = els.size();
          addEntity(els, it["row"]);
          addConditions(els, from, it["conditions"]);
        }
        continue;  // Trenner, Links, Text usw.
      }
      size_t from = els.size();
      addEntity(els, it);
      if (els.size() > from && it.is<JsonObjectConst>()) applyTap(els[from].as<JsonObject>(), it["tap_action"]);
    }
    // Kopf- und Fußzeile (Graph, Knöpfe, Bild)
    for (const char *hf : {"header", "footer"}) {
      JsonVariantConst x = c[hf];
      String ht = x["type"] | "";
      if (ht == "graph" && x["entity"].is<const char *>()) {
        JsonObject e = addEl(els, x, "graph", cols, 2);
        e["stunden"] = x["hours_to_show"] | 24;
      } else if (ht == "buttons") {
        for (JsonVariantConst it : x["entities"].as<JsonArrayConst>()) addEntity(els, it);
      } else if (ht == "picture" && x["image"].is<const char *>()) {
        String img = x["image"] | "";
        if (img.startsWith("/")) { JsonObject e = addEl(els, x, "bild", cols, 2); e["bild"] = img; }
      }
    }
  } else if (type == "heading") {
    addText(els, c["heading"] | title, (String(c["heading_style"] | "title") == "subtitle") ? 14 : 20, cols);
    for (JsonVariantConst b : c["badges"].as<JsonArrayConst>()) addEntity(els, b);
  } else if (type == "markdown") {
    String content = c["content"] | "";
    addText(els, title, 20, cols);
    if (content.indexOf("{{") >= 0 || content.indexOf("{%") >= 0) {
      JsonObject e = els.add<JsonObject>();
      e["typ"] = "markdown";
      e["vorlage"] = content;
      e["breite"] = cols;
      e["hintergrund"] = !(c["text_only"] | false);
    } else {
      addText(els, md_plain(stripTemplates(content)), 14, cols);
    }
  } else if (type == "clock") {
    addEl(els, JsonVariantConst(), "uhr", cols, String(c["clock_size"] | "") == "small" ? 1 : 2);
  } else if (type == "thermostat") {
    addEl(els, c, "thermostat", cols, 2);
  } else if (type == "humidifier") {
    addEl(els, c, "schalter", 0, 0);
  } else if (type == "media-control") {
    addEl(els, c, "media", cols, 2);
  } else if (type == "picture-entity" || type == "picture-glance" || type == "picture" || type == "picture-elements" || type == "image") {
    String cam = c["camera_image"] | "";
    String ent = c["entity"] | "";
    String img = c["image"] | "";
    if (c["image"]["media_content_id"].is<const char *>()) img = c["image"]["media_content_id"] | "";
    if (c["image_entity"].is<const char *>()) cam = c["image_entity"] | "";
    if (!cam.length() && (ent.startsWith("camera.") || ent.startsWith("image."))) cam = ent;
    JsonObject e;
    if (cam.length()) {
      e = addEl(els, JsonVariantConst(), "kamera", cols, 2);
      e["entity"] = cam;
    } else if (img.startsWith("/")) {  // Bild aus HA, z. B. /local/grundriss.jpg
      e = addEl(els, JsonVariantConst(), "bild", cols, 2);
      e["bild"] = img;
    }
    // Bild-Elemente mit Position (style.left/top in %) als Punkte auf dem Bild = Grundriss
    if (!e.isNull() && type == "picture-elements") {
      JsonArray pts = e["punkte"].to<JsonArray>();
      for (JsonVariantConst it : c["elements"].as<JsonArrayConst>()) {
        String l = it["style"]["left"] | "", tp = it["style"]["top"] | "";
        if (!it["entity"].is<const char *>() || !l.endsWith("%") || !tp.endsWith("%")) continue;
        JsonObject p = pts.add<JsonObject>();
        p["entity"] = it["entity"];
        p["x"] = l.toFloat();
        p["y"] = tp.toFloat();
        String et = it["type"] | "";
        if (et == "state-label" || et == "state-badge") p["wert"] = true;
        if (String(it["tap_action"]["action"] | "") == "none") p["aktion"] = "keine";
        const char *ic = iconFromMdi(it["icon"] | "");
        if (ic) p["icon"] = ic;
      }
      if (pts.size()) {
        e["typ"] = "grundriss";
        e["hoehe"] = 3;
        return;  // Punkte ersetzen die einzelnen Kacheln
      }
      e.remove("punkte");
    }
    if (!e.isNull()) {
      if (c["name"].is<const char *>()) e["name"] = c["name"];
      else if (title.length()) e["name"] = title;
    }
    if (type == "picture-entity" && !cam.length() && ent.length() && e.isNull()) addEntity(els, c["entity"]);
    for (JsonVariantConst it : c["entities"].as<JsonArrayConst>()) addEntity(els, it);
    // Elemente auf dem Bild (Zustands-Icons, Beschriftungen) als Kacheln
    for (JsonVariantConst it : c["elements"].as<JsonArrayConst>()) {
      String et = it["type"] | "";
      if (et == "conditional") { size_t from = els.size(); for (JsonVariantConst x : it["elements"].as<JsonArrayConst>()) addEntity(els, x); addConditions(els, from, it["conditions"]); }
      else if (it["entity"].is<const char *>()) addEntity(els, it);
    }
  } else if (type == "alarm-panel") {
    addEl(els, c, "alarm", cols, 0);
  } else if (type == "weather-forecast") {
    addEl(els, c, "wetter", cols, 0);
  } else if (type == "gauge") {
    JsonObject e = addEl(els, c, "gauge", 0, 2);
    if (c["min"].is<float>()) e["min"] = c["min"];
    if (c["max"].is<float>()) e["max"] = c["max"];
    if (c["unit"].is<const char *>()) e["einheit"] = c["unit"];
    if (c["attribute"].is<const char *>()) e["attribut"] = c["attribute"];
    if (c["severity"].is<JsonObjectConst>()) e["stufen"] = c["severity"];
  } else if (type == "history-graph" || type == "statistics-graph") {
    JsonObject e = els.add<JsonObject>();
    e["typ"] = "graph";
    if (title.length()) e["name"] = title;
    e["breite"] = cols;
    e["hoehe"] = 2;
    JsonArray ids = e["entities"].to<JsonArray>();
    for (JsonVariantConst it : c["entities"].as<JsonArrayConst>()) {
      const char *id = it.is<const char *>() ? it.as<const char *>() : (it["entity"] | "");
      if (*id && ids.size() < 4) ids.add(id);
    }
    if (type == "statistics-graph") {
      e["quelle"] = "statistik";
      int days = c["days_to_show"] | 30;
      e["stunden"] = days * 24;
    } else {
      e["stunden"] = c["hours_to_show"] | 24;
    }
    if (!ids.size()) els.remove(els.size() - 1);
  } else if (type == "sensor") {
    if (String(c["graph"] | "line") == "none" || c["graph"].isNull()) {
      JsonObject e = addEl(els, c, "sensor", 0, 0);
      if (c["unit"].is<const char *>()) e["einheit"] = c["unit"];
    } else {
      JsonObject e = addEl(els, c, "graph", cols, 2);
      e["stunden"] = c["hours_to_show"] | 24;
    }
  } else if (type == "statistic") {
    JsonObject e = addEl(els, c, "sensor", 0, 0);
    if (c["unit"].is<const char *>()) e["einheit"] = c["unit"];
  } else if (type == "calendar") {
    for (JsonVariantConst it : c["entities"].as<JsonArrayConst>()) {
      JsonObject e = addEl(els, it, "sensor", cols, 0);
      e["attribut"] = "message";  // nächster Termin
    }
  } else if (type == "todo-list" || type == "shopping-list" || type == "plant-status" || type == "map" || type == "logbook" || type == "area") {
    // als Kacheln: Aufgaben (Anzahl offen), Pflanzen, Personen auf der Karte, Logbuch-Entitäten
    addText(els, title, 20, cols);
    if (!collectEntities(c, els, depth)) {
      String hint = type == "area" ? "Bereich-Karten zeigt das Panel nicht. Bitte die Geräte als Kacheln hinzufügen." : "";
      addText(els, hint, 14, cols);
    }
  } else if (type == "tile" || type == "button" || type == "entity" || type == "light" || type == "entity-button") {
    JsonObject e = addEl(els, c, type == "light" ? "licht" : nullptr, 0, 0);
    if (c["attribute"].is<const char *>()) { e["typ"] = "sensor"; e["attribut"] = c["attribute"]; }
    if (c["unit"].is<const char *>()) e["einheit"] = c["unit"];
    applyTap(e, c["tap_action"]);
    if (!e["entity"].is<const char *>() && !e["dienst"].is<const char *>() && !e["typ"].is<const char *>()) {
      els.remove(els.size() - 1);
      return;
    }
    if (String(e["typ"] | "") == "seite" && !e["name"].is<const char *>() && !e["entity"].is<const char *>()) e["name"] = "Weiter";
  } else if (type == "custom:neonplan3d-card") {
    // NeonPlan 3D: Plan per WebSocket aus der Integration, nativ gezeichnet (neonplan.cpp)
    // Darstellung: Einstellung „neonplan“, je Karte überschreibbar mit kirawt32_modus / kirawt32_bild
    String mode = c["kirawt32_modus"] | cfg.npMode.c_str();
    int rows = max(2, (board_height() - 60) / 104);
    if (mode == "bild") {
      String src = c["kirawt32_bild"] | cfg.npImage.c_str();
      src.trim();
      int w = board_width() - 16, h = rows * 96 + (rows - 1) * 8;
      JsonObject e;
      if (src.startsWith("camera.") || src.startsWith("image.")) {
        e = addEl(els, JsonVariantConst(), "kamera", cols, rows);
        e["entity"] = src;
      } else {
        if (!src.length()) src = ":10000/" + dashPath + "/" + curView;  // Puppet-Add-on, Bild der aktuellen Ansicht
        if (src.indexOf("viewport=") < 0)
          src += String(src.indexOf('?') < 0 ? "?" : "&") + "viewport=" + w + "x" + h + "&format=jpeg";
        e = addEl(els, JsonVariantConst(), "bild", cols, rows);
        e["bild"] = src;
      }
      e["intervall"] = cfg.npSec;
      if (title.length()) e["name"] = title;
      return;
    }
    JsonObject e = addEl(els, JsonVariantConst(), "neonplan", cols, rows);
    for (const char *k : {"plan", "floor", "room", "template", "theme", "accent"})
      if (c[k].is<const char *>()) e[k] = c[k];
    if (c["rooms"].is<JsonArrayConst>()) e["rooms"] = c["rooms"];
    String ans = c["kirawt32_ansicht"] | "";
    if (mode == "liste") ans = "liste";
    if (ans.length()) e["ansicht"] = ans;
  } else if (type == "iframe" || type == "webpage" || type.startsWith("energy-") || type == "distribution") {
    addText(els, title.length() ? title : type, 14, cols);
    addText(els, type == "iframe" || type == "webpage" ? "Webseiten kann das Panel nicht anzeigen." : "Energie-Karten kann das Panel nicht anzeigen.", 14, cols);
  } else {
    // Eigene (HACS-)Karten und alles Unbekannte: enthaltene Karten bzw. Entitäten als Kacheln
    size_t from = els.size();
    if (c["cards"].is<JsonArrayConst>() || c["card"].is<JsonObjectConst>()) {
      addText(els, title, 20, cols);
      for (JsonVariantConst x : c["cards"].as<JsonArrayConst>()) addCard(x, els, cols, depth + 1);
      if (c["card"].is<JsonObjectConst>()) addCard(c["card"], els, cols, depth + 1);
    } else {
      String img = c["image"] | (c["background"] | (c["background_image"] | ""));
      if (img.startsWith("/")) { JsonObject b = addEl(els, JsonVariantConst(), "bild", cols, 2); b["bild"] = img; }
      // Mushroom-Titel usw.
      if (c["title"].is<const char *>() && !c["entity"].is<const char *>()) addText(els, md_plain(stripTemplates(c["title"] | "")), 20, cols);
      collectEntities(c, els, depth);
      if (els.size() > from && els.size() == from + 1) applyTap(els[from].as<JsonObject>(), c["tap_action"]);
    }
    if (els.size() == from) {
      Serial.printf("Karte \"%s\" nicht darstellbar\n", type.c_str());
      addText(els, "Karte „" + type + "“ kann das Panel nicht anzeigen.", 14, cols);
    }
  }
}

static void addCard(JsonVariantConst c, JsonArray els, int cols, int depth) {
  if (depth > 6 || !c.is<JsonObjectConst>()) return;
  size_t from = els.size();
  addCardInner(c, els, cols, depth);
  applyGrid(c, els, from, cols);
  addConditions(els, from, c["visibility"]);
}

bool lovelace_convert(JsonVariantConst cfgv, JsonDocument &out, String &err) {
  out.clear();
  if (cfgv["strategy"].is<JsonObjectConst>()) {
    err = "Dieses Dashboard wird von HA automatisch erstellt.\nBitte in HA: Dashboard bearbeiten → „Kontrolle übernehmen“.";
    return false;
  }
  int cols = cfg.cols ? cfg.cols : (board_width() >= 440 ? 3 : 2);
  JsonArray seiten = out["seiten"].to<JsonArray>();
  dashPath = cfg.dashboard.length() ? cfg.dashboard : cfg.panel;
  viewPaths.clear();
  for (JsonVariantConst v : cfgv["views"].as<JsonArrayConst>())
    if (!(v["subview"] | false)) viewPaths.push_back(v["path"] | "");
  int n = 0;
  for (JsonVariantConst v : cfgv["views"].as<JsonArrayConst>()) {
    n++;
    if (v["subview"] | false) continue;
    curView = v["path"] | "";
    if (!curView.length()) curView = String(n - 1);
    JsonObject s = seiten.add<JsonObject>();
    String t = v["title"] | "";
    if (!t.length()) t = String("Seite ") + n;
    s["titel"] = t;
    JsonArray els = s["elemente"].to<JsonArray>();
    // Kopfzeile einer Abschnitte-Ansicht (z. B. Markdown „Hallo …“)
    if (v["header"]["card"].is<JsonObjectConst>()) {
      size_t from = els.size();
      addCard(v["header"]["card"], els, cols, 0);
      for (size_t i = from; i < els.size(); i++) els[i]["ausrichtung"] = "mitte";
    }
    for (JsonVariantConst c : v["cards"].as<JsonArrayConst>()) addCard(c, els, cols, 0);
    for (JsonVariantConst sec : v["sections"].as<JsonArrayConst>()) {
      size_t from = els.size();
      addText(els, sec["title"] | "", 20, cols);
      for (JsonVariantConst c : sec["cards"].as<JsonArrayConst>()) addCard(c, els, cols, 0);
      addConditions(els, from, sec["visibility"]);
    }
    for (JsonVariantConst b : v["badges"].as<JsonArrayConst>()) {
      size_t from = els.size();
      JsonObject e = addEl(els, b, "sensor", 0, 0);
      if (!e["entity"].is<const char *>()) { els.remove(els.size() - 1); continue; }
      if (b.is<JsonObjectConst>()) addConditions(els, from, b["visibility"]);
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
