// NeonPlan 3D (HA-Integration „neonplan3d“): der Grundriss nativ gezeichnet.
// Die Karte „custom:neonplan3d-card“ braucht einen Browser. Das Panel holt stattdessen den Plan über die
// WebSocket-API der Integration (neonplan3d/building/get) und zeichnet Räume, Wände, Türen und Fenster
// als Draufsicht (2D) oder Schrägansicht mit Wänden (3D). Lampen und Geräte sind antippbare Punkte mit
// Live-Zustand, eingeschaltete Lampen lassen ihren Raum leuchten.
#include "kw.h"
#include <math.h>
#include <algorithm>

LV_FONT_DECLARE(kw_font_14);

namespace {

struct Pt { float x, z; };

struct Room {
  String id, name, tempEnt, temp;
  std::vector<Pt> pts;
  std::vector<uint16_t> tris;
  Pt c{0, 0};
  bool lit = false;
  lv_color_t litCol;
  lv_obj_t *lbl = nullptr;
};

struct Opening {
  Pt a, b;
  uint8_t kind = 0;  // 0 Tür, 1 Fenster, 2 Garagentor
  float sill = 0, h = 2;
  String contact;
  bool open = false;
};

struct Wall { Pt a, b; };

struct Spot {
  String ent, dom;
  float x = 0, z = 0, y = -1;
  int room = -1;
  bool on = false;
  lv_color_t col;
  lv_obj_t *btn = nullptr, *lbl = nullptr;
  lv_obj_t *lbtn = nullptr, *lic = nullptr, *lname = nullptr;  // Listenansicht
};

struct Floor {
  String id, name;
  float elev = 0, wallH = 1.1f;
  std::vector<Room> rooms;
  std::vector<Opening> opens;
  std::vector<Wall> walls;
  std::vector<Spot> spots;
};

struct Plan {
  uint32_t gen = 0, build = 0;
  // aus der Karten-Konfiguration
  String plan, floorWant, room, tmpl, theme, accent;
  std::vector<String> onlyRooms;
  // Zustand
  bool loaded = false, busy = false, dirty = false, streaming = false;
  uint32_t lastTry = 0;
  int revision = -1;
  std::vector<Floor> floors;
  int cur = 0;
  bool iso = true, list = false;  // 3D / 2D / Liste (Kacheln)
  lv_obj_t *listBox = nullptr;
  int rot = 0;  // Drehung in 90°-Schritten
  int w = 0, h = 0;
  lv_obj_t *card = nullptr, *draw = nullptr, *msg = nullptr, *bar = nullptr, *btnMode = nullptr, *btnRot = nullptr;
  std::vector<lv_obj_t *> floorBtns;
  float sc = 1, ox = 0, oy = 0;
  lv_color_t bg, fill, line, text, door, window, alert;
};

std::vector<Plan *> plans;

const int TOP = 34;     // Platz für die Knöpfe oben
const int SPOT = 26;    // Durchmesser der Punkte

lv_color_t hexColor(const String &s, lv_color_t def) {
  if (s.length() != 7 || s[0] != '#') return def;
  return lv_color_hex(strtoul(s.c_str() + 1, nullptr, 16));
}

String domainOf(const String &id) {
  int p = id.indexOf('.');
  return p > 0 ? id.substring(0, p) : "";
}

bool isOn(const String &s) {
  return s == "on" || s == "open" || s == "opening" || s == "closing" || s == "unlocked" || s == "playing" ||
         s == "home" || s == "heat" || s == "cool" || s == "auto" || s == "heat_cool";
}

void applyTheme(Plan *t) {
  String th_ = t->theme;
  if (th_ == "day" || th_ == "tag") {
    t->bg = lv_color_hex(0xEEF1F5); t->fill = lv_color_hex(0xFFFFFF); t->line = lv_color_hex(0x5B6B7D);
    t->text = lv_color_hex(0x44505C); t->door = lv_color_hex(0xD97706); t->window = lv_color_hex(0x0284C7);
  } else if (th_ == "blueprint") {
    t->bg = lv_color_hex(0x0B2545); t->fill = lv_color_hex(0x123A66); t->line = lv_color_hex(0xE6F1FF);
    t->text = lv_color_hex(0xCFE3FF); t->door = lv_color_hex(0xFFD166); t->window = lv_color_hex(0x8FD3FF);
  } else {  // neon (Standard)
    t->bg = lv_color_hex(0x070B14); t->fill = lv_color_hex(0x0F1828); t->line = lv_color_hex(0x22D3EE);
    t->text = lv_color_hex(0x9FB3C8); t->door = lv_color_hex(0xF59E0B); t->window = lv_color_hex(0x7DD3FC);
  }
  t->alert = lv_color_hex(0xEF4444);
  t->line = hexColor(t->accent, t->line);
}

// ---------------- Geometrie ----------------
float area2(const std::vector<Pt> &p) {
  float a = 0;
  for (size_t i = 0; i < p.size(); i++) {
    const Pt &u = p[i], &v = p[(i + 1) % p.size()];
    a += u.x * v.z - v.x * u.z;
  }
  return a;
}

float cross(const Pt &a, const Pt &b, const Pt &c) { return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x); }

bool inTri(const Pt &p, const Pt &a, const Pt &b, const Pt &c) {
  return cross(a, b, p) >= 0 && cross(b, c, p) >= 0 && cross(c, a, p) >= 0;
}

// Ohrenschneiden: auch L- und U-förmige Räume werden richtig gefüllt
void triangulate(const std::vector<Pt> &p, std::vector<uint16_t> &out) {
  int n = p.size();
  std::vector<int> v(n);
  bool ccw = area2(p) > 0;
  for (int i = 0; i < n; i++) v[i] = ccw ? i : n - 1 - i;
  int guard = 0;
  while (v.size() > 3 && guard++ < 2000) {
    bool found = false;
    for (size_t i = 0; i < v.size(); i++) {
      int a = v[(i + v.size() - 1) % v.size()], b = v[i], c = v[(i + 1) % v.size()];
      if (cross(p[a], p[b], p[c]) <= 0) continue;  // einspringende Ecke
      bool inside = false;
      for (int k : v)
        if (k != a && k != b && k != c && inTri(p[k], p[a], p[b], p[c])) { inside = true; break; }
      if (inside) continue;
      out.push_back(a); out.push_back(b); out.push_back(c);
      v.erase(v.begin() + i);
      found = true;
      break;
    }
    if (!found) break;
  }
  if (v.size() >= 3)  // Rest (bzw. bei kaputten Umrissen) als Fächer
    for (size_t i = 1; i + 1 < v.size(); i++) { out.push_back(v[0]); out.push_back(v[i]); out.push_back(v[i + 1]); }
}

bool inPoly(float x, float z, const std::vector<Pt> &p) {
  bool in = false;
  for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
    if (((p[i].z > z) != (p[j].z > z)) && (x < (p[j].x - p[i].x) * (z - p[i].z) / (p[j].z - p[i].z) + p[i].x)) in = !in;
  return in;
}

// Welt (x nach rechts, z im Plan nach unten, y nach oben) -> Bildschirm (relativ zur Zeichenfläche)
void projRaw(const Plan *t, float x, float z, float y, float &sx, float &sy, float *depth = nullptr) {
  float a = (t->rot * 90 + (t->iso ? 35 : 0)) * (float)M_PI / 180;
  float ca = cosf(a), sa = sinf(a);
  float rx = x * ca - z * sa, rz = x * sa + z * ca;
  sx = rx;
  sy = t->iso ? rz * 0.6f - y * 0.9f : rz;
  if (depth) *depth = rz;
}

void proj(const Plan *t, float x, float z, float y, float &sx, float &sy, float *depth = nullptr) {
  projRaw(t, x, z, y, sx, sy, depth);
  sx = sx * t->sc + t->ox;
  sy = sy * t->sc + t->oy;
}

// ---------------- Zeichnen ----------------
struct Item { float depth; uint8_t kind; Pt a, b; float y0, y1; lv_color_t col; lv_opa_t opa; };

void quad(lv_layer_t *layer, const Plan *t, const lv_area_t &co, const Item &it) {
  float ax, ay, bx, by, cx, cy, dx, dy;
  proj(t, it.a.x, it.a.z, it.y0, ax, ay);
  proj(t, it.b.x, it.b.z, it.y0, bx, by);
  proj(t, it.b.x, it.b.z, it.y1, cx, cy);
  proj(t, it.a.x, it.a.z, it.y1, dx, dy);
  lv_draw_triangle_dsc_t d;
  lv_draw_triangle_dsc_init(&d);
  d.bg_color = it.col;
  d.bg_opa = it.opa;
  d.p[0] = {(int32_t)(co.x1 + ax), (int32_t)(co.y1 + ay)};
  d.p[1] = {(int32_t)(co.x1 + bx), (int32_t)(co.y1 + by)};
  d.p[2] = {(int32_t)(co.x1 + cx), (int32_t)(co.y1 + cy)};
  lv_draw_triangle(layer, &d);
  d.p[1] = {(int32_t)(co.x1 + cx), (int32_t)(co.y1 + cy)};
  d.p[2] = {(int32_t)(co.x1 + dx), (int32_t)(co.y1 + dy)};
  lv_draw_triangle(layer, &d);
  if (it.kind == 0) {  // Wandkrone hell
    lv_draw_line_dsc_t l;
    lv_draw_line_dsc_init(&l);
    l.color = t->line;
    l.width = 2;
    l.round_start = l.round_end = 1;
    l.p1 = {(int32_t)(co.x1 + dx), (int32_t)(co.y1 + dy)};
    l.p2 = {(int32_t)(co.x1 + cx), (int32_t)(co.y1 + cy)};
    lv_draw_line(layer, &l);
  }
}

void line(lv_layer_t *layer, const Plan *t, const lv_area_t &co, Pt a, Pt b, float y, lv_color_t c, int w) {
  float ax, ay, bx, by;
  proj(t, a.x, a.z, y, ax, ay);
  proj(t, b.x, b.z, y, bx, by);
  lv_draw_line_dsc_t l;
  lv_draw_line_dsc_init(&l);
  l.color = c;
  l.width = w;
  l.round_start = l.round_end = 1;
  l.p1 = {(int32_t)(co.x1 + ax), (int32_t)(co.y1 + ay)};
  l.p2 = {(int32_t)(co.x1 + bx), (int32_t)(co.y1 + by)};
  lv_draw_line(layer, &l);
}

void drawCb(lv_event_t *e) {
  Plan *t = (Plan *)lv_event_get_user_data(e);
  if (!t->loaded || t->floors.empty()) return;
  lv_layer_t *layer = lv_event_get_layer(e);
  lv_area_t co;
  lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &co);
  const Floor &f = t->floors[t->cur];

  // Böden
  for (const Room &r : f.rooms) {
    lv_draw_triangle_dsc_t d;
    lv_draw_triangle_dsc_init(&d);
    d.bg_color = r.lit ? lv_color_mix(r.litCol, t->fill, 90) : t->fill;
    d.bg_opa = LV_OPA_COVER;
    for (size_t i = 0; i + 2 < r.tris.size(); i += 3) {
      for (int k = 0; k < 3; k++) {
        float sx, sy;
        const Pt &p = r.pts[r.tris[i + k]];
        proj(t, p.x, p.z, 0, sx, sy);
        d.p[k] = {(int32_t)(co.x1 + sx), (int32_t)(co.y1 + sy)};
      }
      lv_draw_triangle(layer, &d);
    }
  }
  // Lichtschein eingeschalteter Lampen
  for (const Spot &s : f.spots) {
    if (!s.on || s.dom != "light") continue;
    float sx, sy;
    proj(t, s.x, s.z, 0, sx, sy);
    int r = max(10, (int)(0.9f * t->sc));
    lv_draw_rect_dsc_t rd;
    lv_draw_rect_dsc_init(&rd);
    rd.bg_color = s.col;
    rd.bg_opa = LV_OPA_30;
    rd.radius = LV_RADIUS_CIRCLE;
    rd.shadow_color = s.col;
    rd.shadow_width = r;
    rd.shadow_opa = LV_OPA_40;
    lv_area_t a = {(int32_t)(co.x1 + sx - r / 2), (int32_t)(co.y1 + sy - r / 2), (int32_t)(co.x1 + sx + r / 2), (int32_t)(co.y1 + sy + r / 2)};
    lv_draw_rect(layer, &rd, &a);
  }

  if (!t->iso) {  // Draufsicht: Wände als Linien, Öffnungen darüber
    for (const Room &r : f.rooms)
      for (size_t i = 0; i < r.pts.size(); i++) line(layer, t, co, r.pts[i], r.pts[(i + 1) % r.pts.size()], 0, t->line, 3);
    for (const Wall &w : f.walls) line(layer, t, co, w.a, w.b, 0, t->line, 3);
    for (const Opening &o : f.opens) {
      line(layer, t, co, o.a, o.b, 0, t->fill, 5);
      line(layer, t, co, o.a, o.b, 0, o.open ? t->alert : (o.kind == 1 ? t->window : t->door), o.kind == 1 ? 3 : 2);
    }
    return;
  }

  // Schrägansicht: Wände und Öffnungen von hinten nach vorn
  std::vector<Item> items;
  items.reserve(64);
  auto addWall = [&](Pt a, Pt b) {
    // gemeinsame Wände benachbarter Räume nur einmal
    for (const Item &it : items)
      if (it.kind == 0 && ((fabsf(it.a.x - b.x) < 0.05f && fabsf(it.a.z - b.z) < 0.05f && fabsf(it.b.x - a.x) < 0.05f && fabsf(it.b.z - a.z) < 0.05f) ||
                           (fabsf(it.a.x - a.x) < 0.05f && fabsf(it.a.z - a.z) < 0.05f && fabsf(it.b.x - b.x) < 0.05f && fabsf(it.b.z - b.z) < 0.05f)))
        return;
    float sx, sy, d1, d2;
    projRaw(t, a.x, a.z, 0, sx, sy, &d1);
    projRaw(t, b.x, b.z, 0, sx, sy, &d2);
    items.push_back({(d1 + d2) / 2, 0, a, b, 0, f.wallH, t->line, LV_OPA_30});
  };
  for (const Room &r : f.rooms)
    for (size_t i = 0; i < r.pts.size(); i++) addWall(r.pts[i], r.pts[(i + 1) % r.pts.size()]);
  for (const Wall &w : f.walls) addWall(w.a, w.b);
  for (const Opening &o : f.opens) {
    float y0 = min(o.sill, f.wallH), y1 = min(o.sill + o.h, f.wallH);
    if (y1 - y0 < 0.05f) y0 = max(0.0f, y1 - 0.15f);
    float sx, sy, d1, d2;
    projRaw(t, o.a.x, o.a.z, 0, sx, sy, &d1);
    projRaw(t, o.b.x, o.b.z, 0, sx, sy, &d2);
    items.push_back({(d1 + d2) / 2 + 0.01f, 1, o.a, o.b, y0, y1, o.open ? t->alert : (o.kind == 1 ? t->window : t->door), LV_OPA_80});
  }
  std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) { return a.depth < b.depth; });
  for (const Item &it : items) quad(layer, t, co, it);
}

// ---------------- Anordnen ----------------
void placeChildren(Plan *t) {
  if (t->floors.empty()) return;
  Floor &f = t->floors[t->cur];
  for (Floor &g : t->floors) {
    bool vis = &g == &f;
    for (Spot &s : g.spots) if (s.btn) { if (vis) lv_obj_remove_flag(s.btn, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(s.btn, LV_OBJ_FLAG_HIDDEN); }
    for (Room &r : g.rooms) if (r.lbl) { if (vis) lv_obj_remove_flag(r.lbl, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(r.lbl, LV_OBJ_FLAG_HIDDEN); }
  }
  for (Room &r : f.rooms) {
    if (!r.lbl) continue;
    float sx, sy;
    proj(t, r.c.x, r.c.z, 0, sx, sy);
    lv_obj_update_layout(r.lbl);
    lv_obj_set_pos(r.lbl, (int)sx - lv_obj_get_width(r.lbl) / 2, (int)sy - lv_obj_get_height(r.lbl) / 2);
  }
  for (Spot &s : f.spots) {
    if (!s.btn) continue;
    float y = t->iso ? (s.y < 0 ? f.wallH : min(s.y, f.wallH)) : 0;
    float sx, sy;
    proj(t, s.x, s.z, y, sx, sy);
    lv_obj_set_pos(s.btn, (int)sx - SPOT / 2, (int)sy - SPOT / 2);
  }
}

void fit(Plan *t) {
  if (t->floors.empty()) return;
  Floor &f = t->floors[t->cur];
  float minx = 1e9, miny = 1e9, maxx = -1e9, maxy = -1e9;
  auto acc = [&](float x, float z, float y) {
    float sx, sy;
    projRaw(t, x, z, y, sx, sy);
    minx = min(minx, sx); maxx = max(maxx, sx); miny = min(miny, sy); maxy = max(maxy, sy);
  };
  for (Room &r : f.rooms)
    for (Pt &p : r.pts) { acc(p.x, p.z, 0); if (t->iso) acc(p.x, p.z, f.wallH); }
  for (Wall &w : f.walls) { acc(w.a.x, w.a.z, 0); acc(w.b.x, w.b.z, 0); }
  if (minx > maxx) return;
  int m = 8 + SPOT / 2;
  float aw = t->w - 2 * m, ah = t->h - TOP - 2 * m;
  float bw = max(0.5f, maxx - minx), bh = max(0.5f, maxy - miny);
  t->sc = min(aw / bw, ah / bh);
  t->ox = m + (aw - bw * t->sc) / 2 - minx * t->sc;
  t->oy = TOP + m + (ah - bh * t->sc) / 2 - miny * t->sc;
  placeChildren(t);
  lv_obj_invalidate(t->draw);
}

// in der Draufsicht so drehen, dass die lange Seite des Plans zur langen Seite der Kachel passt
void autoRotate(Plan *t) {
  if (t->floors.empty()) return;
  bool wasIso = t->iso;
  t->iso = false;
  t->rot = 0;
  float minx = 1e9, minz = 1e9, maxx = -1e9, maxz = -1e9;
  for (Room &r : t->floors[t->cur].rooms)
    for (Pt &p : r.pts) { minx = min(minx, p.x); maxx = max(maxx, p.x); minz = min(minz, p.z); maxz = max(maxz, p.z); }
  if (minx < maxx && ((maxx - minx > maxz - minz) != (t->w > t->h - TOP))) t->rot = 1;
  t->iso = wasIso;
}

void setMsg(Plan *t, const String &s) {
  if (!s.length()) { lv_obj_add_flag(t->msg, LV_OBJ_FLAG_HIDDEN); return; }
  lv_label_set_text(t->msg, s.c_str());
  lv_obj_remove_flag(t->msg, LV_OBJ_FLAG_HIDDEN);
}

void updateModeBtn(Plan *t) {
  lv_label_set_text(lv_obj_get_child(t->btnMode, 0), t->list ? "Liste" : (t->iso ? "3D" : "2D"));
}

void applyMode(Plan *t) {
  updateModeBtn(t);
  auto vis = [](lv_obj_t *o, bool v) { if (!o) return; if (v) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); };
  vis(t->draw, !t->list);
  vis(t->listBox, t->list);
  vis(t->btnRot, !t->list);
  for (lv_obj_t *b : t->floorBtns) vis(b, !t->list);
}

void styleBtn(lv_obj_t *b, Plan *t, bool active) {
  lv_obj_set_style_bg_color(b, active ? t->line : t->fill, 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_80, 0);
  lv_obj_set_style_text_color(lv_obj_get_child(b, 0), active ? t->bg : t->text, 0);
}

lv_obj_t *mkBtn(lv_obj_t *p, Plan *t, const char *txt) {
  lv_obj_t *b = lv_button_create(p);
  lv_obj_set_height(b, 28);
  lv_obj_set_style_pad_hor(b, 10, 0);
  lv_obj_set_style_pad_ver(b, 0, 0);
  lv_obj_set_style_radius(b, 14, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_set_style_border_width(b, 1, 0);
  lv_obj_set_style_border_color(b, t->line, 0);
  lv_obj_t *l = lv_label_create(b);
  lv_obj_set_style_text_font(l, &kw_font_14, 0);
  lv_label_set_text(l, txt);
  lv_obj_center(l);
  styleBtn(b, t, false);
  return b;
}

void showFloor(Plan *t, int idx) {
  t->cur = idx;
  for (size_t i = 0; i < t->floorBtns.size(); i++) styleBtn(t->floorBtns[i], t, (int)i == idx);
  fit(t);
}

// ---------------- Punkte ----------------
const char *spotIcon(const String &dom) {
  if (dom == "light") return ICO_LIGHT;
  if (dom == "cover") return ICO_UP;
  if (dom == "lock") return ICO_LOCK;
  if (dom == "fan") return ICO_FAN;
  if (dom == "climate") return ICO_TEMP;
  if (dom == "media_player") return ICO_PLAY;
  if (dom == "binary_sensor") return ICO_INFO;
  if (dom == "camera") return ICO_CAMERA;
  if (dom == "scene" || dom == "script") return ICO_SCENE;
  return ICO_POWER;
}

bool spotDomain(const String &dom) {
  return dom == "light" || dom == "switch" || dom == "fan" || dom == "input_boolean" || dom == "cover" || dom == "lock" ||
         dom == "climate" || dom == "media_player" || dom == "binary_sensor" || dom == "scene" || dom == "script";
}

void spotLook(Plan *t, Spot &s) {
  lv_color_t c = s.dom == "binary_sensor" ? t->alert : (s.dom == "light" ? s.col : t->line);
  lv_obj_set_style_bg_color(s.btn, s.on ? c : t->bg, 0);
  lv_obj_set_style_bg_opa(s.btn, s.on ? LV_OPA_COVER : LV_OPA_80, 0);
  lv_obj_set_style_border_color(s.btn, s.on ? c : t->text, 0);
  lv_obj_set_style_shadow_width(s.btn, s.on ? 14 : 0, 0);
  lv_obj_set_style_shadow_color(s.btn, c, 0);
  lv_obj_set_style_text_color(s.lbl, s.on ? lv_color_black() : t->text, 0);
  if (s.lbtn) {
    lv_obj_set_style_bg_color(s.lbtn, s.on ? c : t->fill, 0);
    lv_obj_set_style_border_color(s.lbtn, s.on ? c : t->text, 0);
    lv_obj_set_style_text_color(s.lic, s.on ? lv_color_black() : t->line, 0);
    lv_obj_set_style_text_color(s.lname, s.on ? lv_color_black() : t->text, 0);
  }
}

struct SpotRef { Plan *t; uint32_t gen, build; int floor, idx; };

void spotTap(lv_event_t *e) {
  SpotRef *r = (SpotRef *)lv_event_get_user_data(e);
  if (r->gen != tiles_gen || r->t->build != r->build) return;
  Spot &s = r->t->floors[r->floor].spots[r->idx];
  ui_wake();
  if (s.dom == "lock") ha_call("lock", s.on ? "lock" : "unlock", s.ent);
  else if (s.dom == "cover") ha_call("cover", "toggle", s.ent);
  else if (s.dom == "media_player") ha_call("media_player", "media_play_pause", s.ent);
  else if (s.dom == "scene" || s.dom == "script") ha_call(s.dom, "turn_on", s.ent);
  else if (s.dom == "climate" || s.dom == "binary_sensor") return;
  else ha_call("homeassistant", "toggle", s.ent);
}

void refreshRoomGlow(Plan *t, Floor &f) {
  for (Room &r : f.rooms) r.lit = false;
  for (Spot &s : f.spots)
    if (s.dom == "light" && s.on && s.room >= 0) { f.rooms[s.room].lit = true; f.rooms[s.room].litCol = s.col; }
  lv_obj_invalidate(t->draw);
}

void roomLabel(Plan *t, Room &r) {
  if (!r.lbl) return;
  String s = r.name;
  if (r.temp.length()) s += "\n" + r.temp;
  lv_label_set_text(r.lbl, s.c_str());
  if (t->loaded) placeChildren(t);
}

// ---------------- Plan einlesen ----------------
void clearObjs(Plan *t) {
  for (Floor &f : t->floors) {
    for (Spot &s : f.spots) if (s.btn) lv_obj_delete(s.btn);
    for (Room &r : f.rooms) if (r.lbl) lv_obj_delete(r.lbl);
  }
  for (lv_obj_t *b : t->floorBtns) lv_obj_delete(b);
  if (t->listBox) lv_obj_clean(t->listBox);
  t->floorBtns.clear();
  t->floors.clear();
}

bool wanted(Plan *t, const String &id) {
  if (t->onlyRooms.empty()) return true;
  for (const String &r : t->onlyRooms) if (r == id) return true;
  return false;
}

void addSpot(Floor &f, const String &ent, float x, float z, float y) {
  if (!ent.length() || ent == "none") return;
  String dom = domainOf(ent);
  if (!spotDomain(dom)) return;
  for (Spot &s : f.spots) if (s.ent == ent) return;
  Spot s;
  s.ent = ent;
  s.dom = dom;
  s.x = x; s.z = z; s.y = y;
  s.col = lv_color_hex(0xFFC864);
  f.spots.push_back(s);
}

void parse(Plan *t, JsonObjectConst b) {
  clearObjs(t);
  t->build++;
  // Kartenvorlage aus dem Editor: ihre Werte, die eigenen gewinnen
  if (t->tmpl.length())
    for (JsonObjectConst ct : b["card_templates"].as<JsonArrayConst>()) {
      if (t->tmpl != (const char *)(ct["id"] | "")) continue;
      JsonObjectConst c = ct["config"];
      if (!t->floorWant.length()) t->floorWant = c["floor"] | "";
      if (!t->room.length()) t->room = c["room"] | "";
      if (!t->theme.length()) t->theme = c["theme"] | "";
      if (!t->accent.length()) t->accent = c["accent"] | "";
      if (t->onlyRooms.empty()) for (JsonVariantConst r : c["rooms"].as<JsonArrayConst>()) t->onlyRooms.push_back(r.as<const char *>());
    }
  applyTheme(t);
  lv_obj_set_style_bg_color(t->card, t->bg, 0);
  if (t->room.length() && t->onlyRooms.empty()) t->onlyRooms.push_back(t->room);

  int startFloor = -1;
  for (JsonObjectConst fl : b["floors"].as<JsonArrayConst>()) {
    Floor f;
    f.id = fl["id"] | "";
    f.name = fl["name"] | "";
    f.elev = fl["elevation"] | 0.0f;
    float cut = fl["cut_height"] | 1.2f;
    f.wallH = constrain(cut, 0.6f, 1.4f);
    std::map<String, int> roomIdx;
    for (JsonObjectConst r : fl["rooms"].as<JsonArrayConst>()) {
      Room rm;
      rm.id = r["id"] | "";
      if (!wanted(t, rm.id)) continue;
      rm.name = r["name"] | "";
      rm.tempEnt = r["climate"]["temperature"] | "";
      for (JsonArrayConst p : r["points"].as<JsonArrayConst>()) rm.pts.push_back({p[0] | 0.0f, p[1] | 0.0f});
      if (rm.pts.size() < 3) continue;
      for (Pt &p : rm.pts) { rm.c.x += p.x; rm.c.z += p.z; }
      rm.c.x /= rm.pts.size(); rm.c.z /= rm.pts.size();
      if (!inPoly(rm.c.x, rm.c.z, rm.pts)) {  // L-Form: Mitte eines Dreiecks nehmen
        std::vector<uint16_t> tr;
        triangulate(rm.pts, tr);
        if (tr.size() >= 3) { rm.c.x = (rm.pts[tr[0]].x + rm.pts[tr[1]].x + rm.pts[tr[2]].x) / 3; rm.c.z = (rm.pts[tr[0]].z + rm.pts[tr[1]].z + rm.pts[tr[2]].z) / 3; }
      }
      JsonArrayConst lo = r["label_offset"];
      if (lo.size() == 2) { rm.c.x += lo[0] | 0.0f; rm.c.z += lo[1] | 0.0f; }
      triangulate(rm.pts, rm.tris);
      roomIdx[rm.id] = f.rooms.size();
      f.rooms.push_back(rm);
    }
    if (f.rooms.empty()) continue;
    for (JsonObjectConst o : fl["openings"].as<JsonArrayConst>()) {
      auto it = roomIdx.find(o["room_id"] | "");
      if (it == roomIdx.end()) continue;
      const Room &rm = f.rooms[it->second];
      int e = o["edge"] | 0;
      if (e < 0 || e >= (int)rm.pts.size()) continue;
      Pt p = rm.pts[e], q = rm.pts[(e + 1) % rm.pts.size()];
      float len = sqrtf((q.x - p.x) * (q.x - p.x) + (q.z - p.z) * (q.z - p.z));
      if (len < 0.01f) continue;
      float dx = (q.x - p.x) / len, dz = (q.z - p.z) / len;
      float off = o["offset"] | 0.0f, w = o["width"] | 0.9f;
      Opening op;
      op.a = {p.x + dx * (off - w / 2), p.z + dz * (off - w / 2)};
      op.b = {p.x + dx * (off + w / 2), p.z + dz * (off + w / 2)};
      String k = o["type"] | "door";
      op.kind = k == "window" ? 1 : (k == "garage" ? 2 : 0);
      op.sill = o["sill"] | 0.0f;
      op.h = o["height"] | 2.0f;
      op.contact = o["contact"] | "";
      f.opens.push_back(op);
    }
    if (t->onlyRooms.empty())
      for (JsonObjectConst w : fl["walls"].as<JsonArrayConst>())
        f.walls.push_back({{w["a"][0] | 0.0f, w["a"][1] | 0.0f}, {w["b"][0] | 0.0f, w["b"][1] | 0.0f}});
    for (JsonObjectConst p : fl["placements"].as<JsonArrayConst>()) {
      if (String(p["marker"] | "") == "never") continue;
      addSpot(f, p["entity_id"] | "", p["x"] | 0.0f, p["z"] | 0.0f, p["y"].isNull() ? -1.0f : (p["y"] | 0.0f));
    }
    for (JsonObjectConst m : fl["furniture"].as<JsonArrayConst>())
      addSpot(f, m["entity"] | "", m["x"] | 0.0f, m["z"] | 0.0f, (m["elevation"] | 0.0f) + (m["h"] | 0.0f));
    // Punkte den Räumen zuordnen; bei Raumauswahl nur Punkte darin
    for (size_t i = 0; i < f.spots.size();) {
      Spot &s = f.spots[i];
      s.room = -1;
      for (size_t r = 0; r < f.rooms.size(); r++)
        if (inPoly(s.x, s.z, f.rooms[r].pts)) { s.room = r; break; }
      if (s.room < 0 && !t->onlyRooms.empty()) f.spots.erase(f.spots.begin() + i);
      else i++;
    }
    bool want = t->floorWant.length() && f.id == t->floorWant;
    for (Room &r : f.rooms) if (t->room.length() && r.id == t->room) want = true;
    if (want) startFloor = t->floors.size();
    t->floors.push_back(f);
  }
  if (t->floors.empty()) {
    t->loaded = false;
    setMsg(t, t->onlyRooms.empty() ? "Der NeonPlan-Plan enthält noch keine Räume." : "Die gewählten Räume gibt es im Plan nicht.");
    return;
  }
  if (startFloor < 0) {  // Erdgeschoss (Höhe am nächsten an 0)
    startFloor = 0;
    for (size_t i = 0; i < t->floors.size(); i++)
      if (fabsf(t->floors[i].elev) < fabsf(t->floors[startFloor].elev)) startFloor = i;
  }

  // Objekte anlegen
  uint32_t build = t->build, gen = t->gen;
  for (size_t fi = 0; fi < t->floors.size(); fi++) {
    Floor &f = t->floors[fi];
    for (Room &r : f.rooms) {
      if (!r.name.length() && !r.tempEnt.length()) continue;
      r.lbl = lv_label_create(t->draw);
      lv_obj_set_style_text_font(r.lbl, &kw_font_14, 0);
      lv_obj_set_style_text_color(r.lbl, t->text, 0);
      lv_obj_set_style_text_align(r.lbl, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_remove_flag(r.lbl, LV_OBJ_FLAG_CLICKABLE);
      roomLabel(t, r);
    }
    for (size_t si = 0; si < f.spots.size(); si++) {
      Spot &s = f.spots[si];
      s.btn = lv_obj_create(t->draw);
      lv_obj_set_size(s.btn, SPOT, SPOT);
      lv_obj_set_style_radius(s.btn, LV_RADIUS_CIRCLE, 0);
      lv_obj_set_style_border_width(s.btn, 2, 0);
      lv_obj_set_style_pad_all(s.btn, 0, 0);
      lv_obj_set_ext_click_area(s.btn, 8);
      lv_obj_remove_flag(s.btn, LV_OBJ_FLAG_SCROLLABLE);
      s.lbl = lv_label_create(s.btn);
      lv_obj_set_style_text_font(s.lbl, &kw_font_14, 0);
      lv_label_set_text(s.lbl, spotIcon(s.dom));
      lv_obj_center(s.lbl);
      spotLook(t, s);
      SpotRef *ref = new SpotRef{t, gen, build, (int)fi, (int)si};  // lebt bis zum Neuaufbau (bewusst klein)
      lv_obj_add_event_cb(s.btn, spotTap, LV_EVENT_CLICKED, ref);
      lv_obj_add_event_cb(s.btn, [](lv_event_t *e) { delete (SpotRef *)lv_event_get_user_data(e); }, LV_EVENT_DELETE, ref);
    }
  }
  // Listenansicht (Kacheln): Etage · Raum, darunter die Geräte als Knöpfe
  int bw = (t->w - 16 - 6) / 2;
  for (size_t fi = 0; fi < t->floors.size(); fi++) {
    Floor &f = t->floors[fi];
    for (int ri = -1; ri < (int)f.rooms.size(); ri++) {
      bool any = false;
      for (Spot &s : f.spots) if (s.room == ri) { any = true; break; }
      if (!any) continue;
      String head = ri >= 0 ? f.rooms[ri].name : String("Sonstiges");
      if (t->floors.size() > 1 && f.name.length()) head = f.name + " · " + head;
      lv_obj_t *h = lv_label_create(t->listBox);
      lv_obj_set_width(h, lv_pct(100));
      lv_obj_set_style_text_color(h, t->line, 0);
      lv_obj_set_style_text_font(h, &kw_font_14, 0);
      lv_label_set_text(h, head.c_str());
      for (size_t si = 0; si < f.spots.size(); si++) {
        Spot &s = f.spots[si];
        if (s.room != ri) continue;
        s.lbtn = lv_obj_create(t->listBox);
        lv_obj_set_size(s.lbtn, bw, 44);
        lv_obj_set_style_radius(s.lbtn, 10, 0);
        lv_obj_set_style_border_width(s.lbtn, 1, 0);
        lv_obj_set_style_pad_hor(s.lbtn, 10, 0);
        lv_obj_set_style_pad_ver(s.lbtn, 0, 0);
        lv_obj_remove_flag(s.lbtn, LV_OBJ_FLAG_SCROLLABLE);
        s.lic = lv_label_create(s.lbtn);
        lv_obj_set_style_text_font(s.lic, &kw_font_14, 0);
        lv_label_set_text(s.lic, spotIcon(s.dom));
        lv_obj_align(s.lic, LV_ALIGN_LEFT_MID, 0, 0);
        s.lname = lv_label_create(s.lbtn);
        lv_obj_set_style_text_font(s.lname, &kw_font_14, 0);
        lv_label_set_long_mode(s.lname, LV_LABEL_LONG_DOT);
        lv_obj_set_width(s.lname, bw - 50);
        lv_label_set_text(s.lname, s.ent.substring(s.ent.indexOf('.') + 1).c_str());
        lv_obj_align(s.lname, LV_ALIGN_LEFT_MID, 24, 0);
        SpotRef *ref = new SpotRef{t, gen, build, (int)fi, (int)si};
        lv_obj_add_event_cb(s.lbtn, spotTap, LV_EVENT_CLICKED, ref);
        lv_obj_add_event_cb(s.lbtn, [](lv_event_t *e) { delete (SpotRef *)lv_event_get_user_data(e); }, LV_EVENT_DELETE, ref);
        spotLook(t, s);
      }
    }
  }
  if (!lv_obj_get_child_count(t->listBox)) {
    lv_obj_t *l = lv_label_create(t->listBox);
    lv_obj_set_style_text_color(l, t->text, 0);
    lv_label_set_text(l, "Im Plan sind keine Geräte platziert.");
  }
  for (size_t fi = 0; fi < t->floors.size(); fi++) {
    Floor &f = t->floors[fi];
    for (size_t si = 0; si < f.spots.size(); si++)
      ha_watch(f.spots[si].ent, [t, gen, build, fi, si](const String &, const Entity &e) {
        if (gen != tiles_gen || t->build != build) return;
        Floor &f = t->floors[fi];
        Spot &s = f.spots[si];
        s.on = s.dom == "binary_sensor" ? e.state == "on" : isOn(e.state);
        if (s.dom == "light") {
          JsonArrayConst rgb = e.attr["rgb_color"];
          s.col = rgb.size() == 3 ? lv_color_make(rgb[0] | 255, rgb[1] | 200, rgb[2] | 100) : lv_color_hex(0xFFC864);
        }
        if (s.lname) {
          const char *fn = e.attr["friendly_name"] | "";
          if (*fn) lv_label_set_text(s.lname, fn);
        }
        spotLook(t, s);
        refreshRoomGlow(t, f);
      });
    for (size_t ri = 0; ri < f.rooms.size(); ri++)
      if (f.rooms[ri].tempEnt.length())
        ha_watch(f.rooms[ri].tempEnt, [t, gen, build, fi, ri](const String &, const Entity &e) {
          if (gen != tiles_gen || t->build != build) return;
          Room &r = t->floors[fi].rooms[ri];
          r.temp = fmt_state(&e, "");
          roomLabel(t, r);
        });
    for (size_t oi = 0; oi < f.opens.size(); oi++)
      if (f.opens[oi].contact.length())
        ha_watch(f.opens[oi].contact, [t, gen, build, fi, oi](const String &, const Entity &e) {
          if (gen != tiles_gen || t->build != build) return;
          t->floors[fi].opens[oi].open = e.state == "on" || e.state == "open";
          lv_obj_invalidate(t->draw);
        });
  }
  ha_resubscribe();

  // Etagen-Knöpfe (nur ohne feste Etage)
  if (t->floors.size() > 1 && !t->floorWant.length() && !t->room.length())
    for (size_t i = 0; i < t->floors.size(); i++) {
      String n = t->floors[i].name.length() ? t->floors[i].name : String(i + 1);
      lv_obj_t *b = mkBtn(t->bar, t, n.c_str());
      lv_obj_move_to_index(b, i);
      lv_obj_add_event_cb(b, [](lv_event_t *e) {
        Plan *t = (Plan *)lv_event_get_user_data(e);
        lv_obj_t *b = (lv_obj_t *)lv_event_get_target(e);
        for (size_t i = 0; i < t->floorBtns.size(); i++) if (t->floorBtns[i] == b) showFloor(t, i);
      }, LV_EVENT_CLICKED, t);
      t->floorBtns.push_back(b);
    }
  styleBtn(t->btnMode, t, false);
  styleBtn(t->btnRot, t, false);
  t->loaded = true;
  setMsg(t, "");
  applyMode(t);
  t->cur = startFloor;
  autoRotate(t);
  showFloor(t, startFloor);
}

void fetch(Plan *t) {
  t->busy = true;
  t->lastTry = millis();
  uint32_t gen = t->gen;
  JsonDocument c;
  c["type"] = "neonplan3d/building/get";
  if (t->plan.length() && t->plan != "site") c["plan"] = t->plan;
  ha_request(c, [t, gen](bool ok, JsonVariantConst r) {
    if (gen != tiles_gen) return;
    t->busy = false;
    if (!ok) {
      String code = r["code"] | "";
      if (code == "unknown_command") setMsg(t, "NeonPlan 3D ist in Home Assistant nicht installiert.");
      else if (code == "not_found") setMsg(t, "Den NeonPlan-Plan „" + t->plan + "“ gibt es nicht.");
      else if (code == "not_loaded") setMsg(t, "NeonPlan 3D ist in Home Assistant nicht eingerichtet.");
      else setMsg(t, String("NeonPlan 3D: ") + (const char *)(r["message"] | "Fehler"));
      return;
    }
    t->revision = r["revision"] | 0;
    parse(t, r["building"]);
  });
  if (!t->streaming) {  // bei Änderungen im Editor neu laden
    t->streaming = true;
    JsonDocument s;
    s["type"] = "neonplan3d/building/subscribe";
    s["plan"] = t->plan.length() && t->plan != "site" ? t->plan : "main";
    ha_stream(s, [t, gen](JsonObjectConst ev) {
      if (gen != tiles_gen) return;
      int rev = ev["revision"] | -1;
      if (rev >= 0 && rev != t->revision) t->dirty = true;
    });
  }
}

}  // namespace

// ---------------- öffentlich ----------------
lv_obj_t *neonplan_create(const TileCtx &c) {
  Plan *t = new Plan();
  t->gen = tiles_gen;
  t->w = c.w;
  t->h = c.h;
  JsonObjectConst d = c.def;
  t->plan = d["plan"] | "";
  t->floorWant = d["floor"] | "";
  t->room = d["room"] | "";
  t->tmpl = d["template"] | "";
  t->theme = d["theme"] | "";
  t->accent = d["accent"] | "";
  for (JsonVariantConst r : d["rooms"].as<JsonArrayConst>()) t->onlyRooms.push_back(r.as<const char *>());
  String view = d["ansicht"] | "3d";
  t->iso = view != "2d";
  t->list = view == "liste";
  applyTheme(t);

  t->card = lv_obj_create(c.parent);
  lv_obj_set_size(t->card, c.w, c.h);
  lv_obj_set_style_pad_all(t->card, 0, 0);
  lv_obj_set_style_border_width(t->card, 0, 0);
  lv_obj_set_style_radius(t->card, 12, 0);
  lv_obj_set_style_bg_color(t->card, t->bg, 0);
  lv_obj_set_style_clip_corner(t->card, true, 0);
  lv_obj_remove_flag(t->card, LV_OBJ_FLAG_SCROLLABLE);

  t->draw = lv_obj_create(t->card);
  lv_obj_remove_style_all(t->draw);
  lv_obj_set_size(t->draw, c.w, c.h);
  lv_obj_remove_flag(t->draw, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(t->draw, drawCb, LV_EVENT_DRAW_MAIN, t);

  t->listBox = lv_obj_create(t->card);
  lv_obj_remove_style_all(t->listBox);
  lv_obj_set_size(t->listBox, c.w, c.h - TOP);
  lv_obj_set_pos(t->listBox, 0, TOP);
  lv_obj_set_style_pad_all(t->listBox, 8, 0);
  lv_obj_set_style_pad_row(t->listBox, 6, 0);
  lv_obj_set_style_pad_column(t->listBox, 6, 0);
  lv_obj_set_flex_flow(t->listBox, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_scroll_dir(t->listBox, LV_DIR_VER);
  lv_obj_add_flag(t->listBox, LV_OBJ_FLAG_HIDDEN);

  t->bar = lv_obj_create(t->card);
  lv_obj_remove_style_all(t->bar);
  lv_obj_set_size(t->bar, c.w - 12, 30);
  lv_obj_set_pos(t->bar, 6, 4);
  lv_obj_set_flex_flow(t->bar, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(t->bar, 4, 0);
  lv_obj_set_scroll_dir(t->bar, LV_DIR_HOR);
  lv_obj_set_scrollbar_mode(t->bar, LV_SCROLLBAR_MODE_OFF);
  t->btnMode = mkBtn(t->bar, t, "3D");
  updateModeBtn(t);
  lv_obj_add_event_cb(t->btnMode, [](lv_event_t *e) {
    Plan *t = (Plan *)lv_event_get_user_data(e);
    // 3D -> 2D -> Liste -> 3D
    if (t->list) { t->list = false; t->iso = true; }
    else if (t->iso) t->iso = false;
    else t->list = true;
    applyMode(t);
    if (!t->list) fit(t);
  }, LV_EVENT_CLICKED, t);
  t->btnRot = mkBtn(t->bar, t, ICO_RIGHT);
  lv_obj_add_event_cb(t->btnRot, [](lv_event_t *e) {
    Plan *t = (Plan *)lv_event_get_user_data(e);
    t->rot = (t->rot + 1) % 4;
    fit(t);
  }, LV_EVENT_CLICKED, t);

  t->msg = lv_label_create(t->card);
  lv_obj_set_width(t->msg, c.w - 24);
  lv_label_set_long_mode(t->msg, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_align(t->msg, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_color(t->msg, t->text, 0);
  lv_obj_center(t->msg);
  setMsg(t, "NeonPlan 3D wird geladen …");

  plans.push_back(t);
  if (ha_ok()) fetch(t);
  return t->card;
}

void neonplan_loop() {
  uint32_t now = millis();
  for (Plan *t : plans) {
    if (t->busy || !ha_ok() || ui_saver_active()) continue;
    if (t->dirty || (!t->loaded && (!t->lastTry || now - t->lastTry > 15000))) {
      t->dirty = false;
      fetch(t);
      return;  // höchstens eine Abfrage pro Durchlauf
    }
  }
}

void neonplan_reset() {
  for (Plan *t : plans) delete t;  // die LVGL-Objekte löscht der Neuaufbau
  plans.clear();
}
