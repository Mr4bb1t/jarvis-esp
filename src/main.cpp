#include <Arduino.h>
#include <TFT_eSPI.h>
#include <esp_heap_caps.h>
#include <lvgl.h>

#include "assistant.h"
#include "audio_io.h"
#include "board_config.h"
#include "config_store.h"
#include "setup_portal.h"
#include "touch_ft6336.h"
#include "ui.h"
#include "wifi_manager.h"

TFT_eSPI tft;
TouchFT6336 touch;
WifiManager wifi;
DeviceConfig config;
AudioIO audio;
Assistant assistant;
SetupPortal portal(config);

static lv_disp_draw_buf_t draw_buf;
static lv_disp_drv_t disp_drv;
static lv_indev_drv_t indev_drv;
static lv_color_t *buf1 = nullptr;
static lv_color_t *buf2 = nullptr;

static void *alloc_draw_buffer(size_t bytes) {
    void *ptr = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (ptr == nullptr) {
        ptr = heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    }
    return ptr;
}

static void display_flush(lv_disp_drv_t *disp, const lv_area_t *area,
                          lv_color_t *color_p) {
    const uint32_t w = area->x2 - area->x1 + 1;
    const uint32_t h = area->y2 - area->y1 + 1;

    tft.startWrite();
    tft.setAddrWindow(area->x1, area->y1, w, h);
    tft.pushColors(reinterpret_cast<uint16_t *>(color_p), w * h, true);
    tft.endWrite();

    lv_disp_flush_ready(disp);
}

static void touch_read(lv_indev_drv_t *drv, lv_indev_data_t *data) {
    (void)drv;

    uint16_t x = 0;
    uint16_t y = 0;

    if (touch.read(x, y)) {
        data->point.x = x;
        data->point.y = y;
        data->state = LV_INDEV_STATE_PR;
    } else {
        data->state = LV_INDEV_STATE_REL;
    }
}

void setup() {
    Serial.begin(115200);
    delay(150);
    Serial.println();
    Serial.println("========================================");
    Serial.println(" JARVIS / ES3C28P");
    Serial.println(" ESP32-S3 + ILI9341V + FT6336G + LVGL");
    Serial.println("========================================");

    pinMode(ES3C28P_LCD_BL, OUTPUT);
    digitalWrite(ES3C28P_LCD_BL, LOW);

    tft.init();
    tft.setRotation(0);
    tft.fillScreen(TFT_BLACK);

    lv_init();

    const size_t buffer_pixels = UI_SCREEN_W * 40;
    const size_t buffer_bytes = buffer_pixels * sizeof(lv_color_t);

    buf1 = static_cast<lv_color_t *>(alloc_draw_buffer(buffer_bytes));
    buf2 = static_cast<lv_color_t *>(alloc_draw_buffer(buffer_bytes));

    if (buf1 == nullptr || buf2 == nullptr) {
        Serial.println("[lvgl] FATAL: sem memoria para os buffers de desenho");
        while (true) {
            delay(1000);
        }
    }

    lv_disp_draw_buf_init(&draw_buf, buf1, buf2, buffer_pixels);

    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = UI_SCREEN_W;
    disp_drv.ver_res = UI_SCREEN_H;
    disp_drv.flush_cb = display_flush;
    disp_drv.draw_buf = &draw_buf;
    disp_drv.full_refresh = 0;
    lv_disp_t *disp = lv_disp_drv_register(&disp_drv);
    (void)disp;

    const bool touch_ok = touch.begin(Wire);

    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = touch_read;
    lv_indev_t *indev = lv_indev_drv_register(&indev_drv);

    lv_group_t *group = lv_group_create();
    lv_group_set_default(group);
    lv_indev_set_group(indev, group);

    config.begin();
    wifi.begin();
    wifi.setAutoReconnect(true);

    // O audio pode falhar sem impedir a configuracao pela tela/portal; a UI
    // mostra o estado real. O codec usa o mesmo barramento I2C do touch.
    audio.begin();
    audio.setVolume(config.volume());
    assistant.begin(config, audio);

    Serial.printf("[cfg] wifi=%s api=%s modelo=%s\n",
                  config.hasWifi() ? "sim" : "nao",
                  config.hasApi() ? "sim" : "nao", config.model().c_str());

    ui_init(wifi, config, portal, assistant);

    // Primeiro frame ainda com backlight apagado: evita flash branco no boot.
    lv_tick_inc(5);
    lv_timer_handler();
    digitalWrite(ES3C28P_LCD_BL, HIGH);

    Serial.printf("[sys] touch=%s  heap=%u  psramFound=%d  psramTotal=%u  psramFree=%u\n",
                  touch_ok ? "OK" : "OFF",
                  static_cast<unsigned>(ESP.getFreeHeap()),
                  psramFound() ? 1 : 0,
                  static_cast<unsigned>(ESP.getPsramSize()),
                  static_cast<unsigned>(ESP.getFreePsram()));
}

void loop() {
    static uint32_t lastTick = millis();

    const uint32_t now = millis();
    const uint32_t elapsed = now - lastTick;
    if (elapsed > 0) {
        lv_tick_inc(elapsed);
        lastTick = now;
    }

    wifi.loop();
    portal.loop();
    ui_process();
    lv_timer_handler();

    delay(2);
}
