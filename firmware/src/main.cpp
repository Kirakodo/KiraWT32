// KiraWT32 – Panel für das WT32-SC01: Home Assistant oder Standard (eigenes Layout aus dem Designer)
#include "kw.h"

void kw_command(JsonObjectConst d) {
  String panel = d["panel"] | "alle";
  if (panel != "alle" && panel != cfg.panel) return;
  String a = d["aktion"] | "";
  if (a == "popup") {
    if (cfg.popups) ui_popup(d["titel"] | "Hinweis", d["text"] | "", d["dauer"] | 0);
  } else if (a == "seite") {
    ui_wake();
    ui_set_page(d["seite"] | 0);
  } else if (a == "helligkeit") {
    cfg.bright = constrain((int)(d["wert"] | (int)cfg.bright), 5, 100);
  } else if (a == "neu_laden") {
    layout_reload(true);
  } else if (a == "sperren") {
    ui_lock();
  } else if (a == "wecken") {
    ui_wake();
  } else if (a == "schlafen") {
    ui_sleep();
  } else if (a == "update") {
    ota_check_now(true);
  } else if (a == "ausgang" || a == "pwm") {
    gpio_set(d["pin"] | -1, d["wert"] | 0);
  } else if (a == "neustart") {
    ESP.restart();
  }
}

void setup() {
  Serial.setRxBufferSize(4096);
  Serial.begin(115200);
  Serial.printf("\nKiraWT32 %s\n", kw_version());
  settings_load();
  fs_init();
  board_init();
  ui_init();
  net_init();
  http_init();
  ha_init();
  ha_on_command(kw_command);
  layout_init();
  ota_init();
  gpio_init();
  mqtt_init();
  usb_init();
  web_init();
  lv_timer_handler();
}

void loop() {
  usb_loop();
  web_loop();
  http_loop();
  net_loop();
  ha_loop();
  layout_loop();
  tiles_loop();
  ui_loop();
  ota_loop();
  gpio_loop();
  mqtt_loop();
  board_loop();
  delay(2);
}
