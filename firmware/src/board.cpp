// WT32-SC01: ST7796 (SPI) + FT6336U (I2C) mit LovyanGFX, Anbindung an LVGL 9
#include "kw.h"
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7796 panel;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;
  lgfx::Touch_FT5x06 touch;

 public:
  LGFX() {
    {
      auto c = bus.config();
      c.spi_host = HSPI_HOST;
      c.spi_mode = 0;
      c.freq_write = 40000000;
      c.freq_read = 16000000;
      c.spi_3wire = true;
      c.use_lock = true;
      c.dma_channel = SPI_DMA_CH_AUTO;
      c.pin_sclk = 14;
      c.pin_mosi = 13;
      c.pin_miso = -1;
      c.pin_dc = 21;
      bus.config(c);
      panel.setBus(&bus);
    }
    {
      auto c = panel.config();
      c.pin_cs = 15;
      c.pin_rst = 22;
      c.pin_busy = -1;
      c.panel_width = 320;
      c.panel_height = 480;
      c.offset_x = 0;
      c.offset_y = 0;
      c.offset_rotation = 0;
      c.readable = false;
      c.invert = false;
      c.rgb_order = false;
      c.dlen_16bit = false;
      c.bus_shared = false;
      panel.config(c);
    }
    {
      auto c = light.config();
      c.pin_bl = 23;
      c.invert = false;
      c.freq = 44100;
      c.pwm_channel = 7;
      light.config(c);
      panel.setLight(&light);
    }
    {
      auto c = touch.config();
      c.i2c_port = 1;
      c.i2c_addr = 0x38;
      c.pin_sda = 18;
      c.pin_scl = 19;
      c.pin_int = 39;
      c.freq = 400000;
      c.x_min = 0;
      c.x_max = 319;
      c.y_min = 0;
      c.y_max = 479;
      c.bus_shared = false;
      c.offset_rotation = 0;
      touch.config(c);
      panel.setTouch(&touch);
    }
    setPanel(&panel);
  }
};

static LGFX lcd;
static lv_display_t *disp;
static lv_indev_t *indev;
static uint32_t lastTouch = 0;
static bool blockUntilRelease = false;
static const int BUF_LINES = 40;

static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
  uint32_t w = lv_area_get_width(a), h = lv_area_get_height(a);
  lcd.startWrite();
  lcd.pushImageDMA(a->x1, a->y1, w, h, (lgfx::rgb565_t *)px);
  lcd.waitDMA();
  lcd.endWrite();
  lv_display_flush_ready(d);
}

static void touch_cb(lv_indev_t *, lv_indev_data_t *data) {
  lgfx::touch_point_t tp;
  bool pressed = lcd.getTouch(&tp.x, &tp.y);
  if (pressed) {
    lastTouch = millis();
    if (ui_saver_active()) {
      // Erste Berührung weckt nur auf, löst nichts aus
      ui_wake();
      blockUntilRelease = true;
    }
  }
  if (blockUntilRelease) {
    if (!pressed) blockUntilRelease = false;
    data->state = LV_INDEV_STATE_RELEASED;
    return;
  }
  data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  if (pressed) {
    data->point.x = tp.x;
    data->point.y = tp.y;
  }
}

static uint32_t tick_cb() { return millis(); }

void board_init() {
  lcd.init();
  lcd.setRotation(cfg.rotation & 3);
  lcd.setBrightness(0);
  lcd.fillScreen(TFT_BLACK);

  lv_init();
  lv_tick_set_cb(tick_cb);
  disp = lv_display_create(lcd.width(), lcd.height());
  size_t bufBytes = lcd.width() * BUF_LINES * 2;
  void *b1 = heap_caps_malloc(bufBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  void *b2 = heap_caps_malloc(bufBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  lv_display_set_buffers(disp, b1, b2, bufBytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(disp, flush_cb);

  indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, touch_cb);
  lastTouch = millis();
}

void board_loop() { lv_timer_handler(); }

void board_set_brightness(uint8_t percent) {
  static int last = -1;
  int v = percent == 0 ? 0 : map(constrain(percent, 1, 100), 1, 100, 3, 255);
  if (v != last) {
    lcd.setBrightness(v);
    last = v;
  }
}

uint32_t board_idle_ms() { return millis() - lastTouch; }
void board_touch_block_until_release() { blockUntilRelease = true; }
int board_width() { return lcd.width(); }
int board_height() { return lcd.height(); }

// JPEG (z. B. Kamerabild) in RGB565-Puffer (natives Byte-Format für LVGL), eingepasst
bool board_jpg_to_rgb565(const uint8_t *jpg, size_t len, uint16_t *out, int w, int h) {
  static LGFX_Sprite *spr = nullptr;
  if (!spr) {
    spr = new LGFX_Sprite();
    spr->setPsram(true);
    spr->setColorDepth(16);
  }
  if (spr->width() != w || spr->height() != h) {
    spr->deleteSprite();
    if (!spr->createSprite(w, h)) return false;
  }
  spr->fillScreen(TFT_BLACK);
  // Bildgröße lesen und passend skalieren
  // JPEG oder PNG (an der Kennung erkannt); scale 0 = einpassen
  bool png = len > 8 && jpg[0] == 0x89 && jpg[1] == 'P' && jpg[2] == 'N' && jpg[3] == 'G';
  bool ok = png ? spr->drawPng(jpg, len, 0, 0, w, h, 0, 0, 0.0f, 0.0f, lgfx::datum_t::middle_center)
                : spr->drawJpg(jpg, len, 0, 0, w, h, 0, 0, 0.0f, 0.0f, lgfx::datum_t::middle_center);
  if (!ok) return false;
  const uint16_t *src = (const uint16_t *)spr->getBuffer();
  for (int i = 0; i < w * h; i++) {
    uint16_t v = src[i];
    out[i] = (v >> 8) | (v << 8);  // Sprite speichert byte-vertauscht
  }
  return true;
}
