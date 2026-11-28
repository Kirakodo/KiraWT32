// Freie Anschlüsse des WT32-SC01 als Eingang, Ausgang (Relais), Analog oder PWM.
// Konfiguration im Konfigurator (Einstellung "gpio"), Steuerung über MQTT oder HA-Ereignis.
#include "kw.h"

std::vector<GpioPin> gpios;

// Freie Pins an den Stiftleisten (Display/Touch/Flash/PSRAM belegt; 0 und 12 = Startpins, ausgelassen)
struct PinInfo { uint8_t pin; bool out; bool adc; };
static const PinInfo PINS[] = {{2, true, false},  {4, true, false},  {5, true, false},  {25, true, false},
                               {26, true, false}, {27, true, false}, {32, true, true},  {33, true, true},
                               {34, false, true}, {35, false, true}, {36, false, true}};

static const PinInfo *info(int pin) {
  for (auto &p : PINS)
    if (p.pin == pin) return &p;
  return nullptr;
}

void gpio_allowed(JsonArray out) {
  for (auto &p : PINS) {
    JsonObject o = out.add<JsonObject>();
    o["pin"] = p.pin;
    o["ausgang"] = p.out;
    o["analog"] = p.adc;
  }
}

static int pwmChannel(const GpioPin &g) {
  int ch = 0;
  for (auto &x : gpios) {
    if (&x == &g) return ch;
    if (x.mode == "pwm") ch++;
  }
  return ch;
}

void gpio_init() {
  gpios.clear();
  JsonDocument d;
  if (deserializeJson(d, cfg.gpio)) return;
  for (JsonObjectConst o : d.as<JsonArrayConst>()) {
    int pin = o["pin"] | -1;
    const PinInfo *pi = info(pin);
    String mode = o["modus"] | "";
    if (!pi || mode == "" || mode == "aus") continue;
    if ((mode == "ausgang" || mode == "pwm") && !pi->out) continue;
    if (mode == "analog" && !pi->adc) continue;
    bool dup = false;
    for (auto &g : gpios) dup |= g.pin == pin;
    if (dup) continue;
    GpioPin g;
    g.pin = pin;
    g.mode = mode;
    g.name = o["name"] | "";
    if (!g.name.length()) g.name = "GPIO " + String(pin);
    g.invert = o["invertiert"] | false;
    g.pullup = o["pullup"] | true;
    gpios.push_back(g);
  }
  for (auto &g : gpios) {
    if (g.mode == "eingang") {
      pinMode(g.pin, (g.pullup && g.pin < 34) ? INPUT_PULLUP : INPUT);
      g.lastRaw = digitalRead(g.pin);
      g.value = g.lastRaw ^ (g.invert ? 1 : 0);
    } else if (g.mode == "ausgang") {
      pinMode(g.pin, OUTPUT);
      digitalWrite(g.pin, g.invert ? HIGH : LOW);
      g.value = 0;
    } else if (g.mode == "pwm") {
      int ch = pwmChannel(g);
      ledcSetup(ch, 5000, 10);
      ledcAttachPin(g.pin, ch);
      ledcWrite(ch, g.invert ? 1023 : 0);
      g.value = 0;
    } else if (g.mode == "analog") {
      pinMode(g.pin, INPUT);
      g.value = analogReadMilliVolts(g.pin);
    }
    Serial.printf("GPIO %d: %s (%s)\n", g.pin, g.mode.c_str(), g.name.c_str());
  }
}

struct GWatch { int pin; GpioCb cb; };
static std::vector<GWatch> gwatches;
void gpio_watch(int pin, GpioCb cb) {
  gwatches.push_back({pin, cb});
  int v = gpio_get(pin);
  if (v >= 0) cb(v);
}
void gpio_clear_watches() { gwatches.clear(); }
int gpio_get(int pin) {
  for (auto &g : gpios)
    if (g.pin == pin) return g.value;
  return -1;
}

static void changed(GpioPin &g) {
  for (auto &w : gwatches)
    if (w.pin == g.pin) w.cb(g.value);
  mqtt_publish_gpio(g);
  JsonDocument e;
  e["panel"] = cfg.panel;
  e["pin"] = g.pin;
  e["name"] = g.name;
  if (g.mode == "eingang" || g.mode == "ausgang") e["zustand"] = g.value ? "an" : "aus";
  else e["wert"] = g.value;
  if (g.mode == "eingang") ha_fire("kirawt32_eingang", e.as<JsonObjectConst>());
}

bool gpio_set(int pin, int value) {
  for (auto &g : gpios) {
    if (g.pin != pin) continue;
    if (g.mode == "ausgang") {
      g.value = value ? 1 : 0;
      digitalWrite(g.pin, (g.value ^ (g.invert ? 1 : 0)) ? HIGH : LOW);
    } else if (g.mode == "pwm") {
      g.value = constrain(value, 0, 100);
      int duty = g.value * 1023 / 100;
      ledcWrite(pwmChannel(g), g.invert ? 1023 - duty : duty);
    } else {
      return false;
    }
    changed(g);
    return true;
  }
  return false;
}

void gpio_loop() {
  uint32_t now = millis();
  for (auto &g : gpios) {
    if (g.mode == "eingang") {
      int raw = digitalRead(g.pin);
      if (raw != g.lastRaw) {
        g.lastRaw = raw;
        g.changedAt = now;
      } else if (g.changedAt && now - g.changedAt > 50) {  // entprellt
        g.changedAt = 0;
        int v = raw ^ (g.invert ? 1 : 0);
        if (v != g.value) {
          g.value = v;
          changed(g);
        }
      }
    } else if (g.mode == "analog" && now - g.lastRead > 5000) {
      g.lastRead = now;
      int mv = analogReadMilliVolts(g.pin);
      if (abs(mv - g.value) > 20) {
        g.value = mv;
        mqtt_publish_gpio(g);
        for (auto &w : gwatches)
          if (w.pin == g.pin) w.cb(g.value);
      }
    }
  }
}
