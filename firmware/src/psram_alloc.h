#pragma once
#include <ArduinoJson.h>
#include <esp_heap_caps.h>

// ArduinoJson-Speicher im PSRAM (spart internen RAM für WLAN/TLS)
struct SpiRamAllocator : ArduinoJson::Allocator {
  void *allocate(size_t n) override {
    void *p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return p ? p : malloc(n);
  }
  void deallocate(void *p) override { heap_caps_free(p); }
  void *reallocate(void *p, size_t n) override {
    void *r = heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return r ? r : realloc(p, n);
  }
  static ArduinoJson::Allocator *instance() {
    static SpiRamAllocator a;
    return &a;
  }
};
