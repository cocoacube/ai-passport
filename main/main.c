// main/main.c —— 小工具模板：初始化、按键分发、声音、存储、背光。界面与玩法在 app.c。
#include "app.h"
#include "bsp_audio.h"
#include "bsp_battery.h"
#include "bsp_button.h"
#include "bsp_display.h"
#include "bsp_i2c.h"
#include "bsp_pins.h"
#include "key_guard.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "app";

#define TICK_MS          50
#define DIM_AFTER_MS     (60LL * 1000)   // 无操作调暗
#define OFF_AFTER_MS     (300LL * 1000)  // 无操作熄屏
#define BATTERY_EVERY_MS (30LL * 1000)
#define BRIGHT_FULL      80
#define BRIGHT_DIM       10
#define KEY_GUARD_MAX_US (10LL * 1000 * 1000)

typedef struct { bsp_btn_t btn; bsp_btn_ev_t event; } input_event_t;
typedef struct { int freq, ms; } beep_t;

static QueueHandle_t s_input_queue;   // 按键回调 → app_task
static QueueHandle_t s_beep_queue;    // app_beep → beep_task；音频不可用时为 NULL
static volatile bool s_input_ready;
static key_guard_t s_key_guard;       // 见 key_guard.h
static nvs_handle_t s_nvs;
static bool s_nvs_ok, s_battery_ok;
static lv_obj_t *s_battery;           // 右上角电量，位于 top layer

static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }

uint32_t app_random(uint32_t bound) { return bound ? esp_random() % bound : 0; }

uint32_t app_load(const char *key, uint32_t fallback) {
    uint32_t value;
    return s_nvs_ok && nvs_get_u32(s_nvs, key, &value) == ESP_OK ? value : fallback;
}

void app_save(const char *key, uint32_t value) {
    if (!s_nvs_ok) return;
    if (nvs_set_u32(s_nvs, key, value) != ESP_OK || nvs_commit(s_nvs) != ESP_OK) {
        ESP_LOGW(TAG, "保存失败: %s", key);
    }
}

void app_beep(int freq_hz, int duration_ms) {
    const beep_t beep = { freq_hz < 100 ? 100 : freq_hz > 4000 ? 4000 : freq_hz,
                          duration_ms < 10 ? 10 : duration_ms > 1000 ? 1000 : duration_ms };
    if (s_beep_queue) (void)xQueueSend(s_beep_queue, &beep, 0);
}

// 独占音频：播完队列后等 DMA 排空，再让 codec 休眠。
static void beep_task(void *arg) {
    (void)arg;
    enum { RATE = 16000, CHUNK = 160 };
    static int16_t pcm[CHUNK];
    beep_t beep;
    for (;;) {
        if (xQueueReceive(s_beep_queue, &beep, portMAX_DELAY) != pdTRUE) continue;
        if (bsp_audio_wake() != ESP_OK || bsp_audio_set_format(RATE, 16, 1) != ESP_OK) {
            (void)bsp_audio_sleep();
            continue;
        }
        bsp_audio_set_volume(60);
        do {
            uint32_t phase = 0;
            for (int left = RATE / 1000 * beep.ms; left > 0; left -= CHUNK) {
                for (int i = 0; i < CHUNK; i++, phase += (uint32_t)beep.freq * 2) {
                    pcm[i] = i >= left ? 0 : (phase / RATE) % 2 ? 5000 : -5000;
                }
                if (bsp_audio_write(pcm, sizeof(pcm)) != ESP_OK) break;
            }
        } while (xQueueReceive(s_beep_queue, &beep, pdMS_TO_TICKS(100)) == pdTRUE);
        if (bsp_audio_sleep() != ESP_OK) ESP_LOGW(TAG, "codec 休眠失败");
    }
}

static void app_task(void *arg) {
    (void)arg;
    int64_t last_input = now_ms(), next_battery = 0, next_tick = 0;
    int brightness = BRIGHT_FULL;
    bool swallow = false;  // 熄屏时的那次按键只负责亮屏

    for (;;) {
        input_event_t in;
        const bool got = xQueueReceive(s_input_queue, &in, pdMS_TO_TICKS(TICK_MS)) == pdTRUE;
        const int64_t now = now_ms();
        if (got) {
            last_input = now;
            if (in.event == BSP_BTN_PRESS) swallow = brightness == 0;
        }
        const int64_t idle = now - last_input;
        const int target = idle > OFF_AFTER_MS ? 0 : idle > DIM_AFTER_MS ? BRIGHT_DIM : BRIGHT_FULL;
        if (target != brightness) bsp_display_backlight((uint8_t)(brightness = target));

        const int soc = now >= next_battery && s_battery_ok ? bsp_battery_soc() : -1;
        if (!bsp_lvgl_lock(500)) continue;
        if (got && !swallow) {
            const app_key_t key = in.btn == BSP_BTN_UP ? APP_KEY_UP
                                : in.btn == BSP_BTN_DOWN ? APP_KEY_DOWN : APP_KEY_OK;
            if (in.event == BSP_BTN_PRESS) app_key(key, APP_PRESS);
            else if (in.event == BSP_BTN_CLICK) app_key(key, APP_CLICK);
            else if (in.event == BSP_BTN_LONG) app_key(key, APP_LONG);
        }
        if (now >= next_tick) {
            next_tick = now + TICK_MS;
            app_tick((uint32_t)now);
        }
        if (now >= next_battery) {
            next_battery = now + BATTERY_EVERY_MS;
            if (soc < 0) lv_label_set_text(s_battery, "--");
            else         lv_label_set_text_fmt(s_battery, "%d%%", soc);
        }
        bsp_lvgl_unlock();
    }
}

// 按键回调运行在共享 esp_timer 任务：只入队。守卫必须先于就绪判断（见 key_guard.h）。
static void on_key(bsp_btn_t btn, bsp_btn_ev_t ev, void *user) {
    (void)user;
    if (key_guard_consume(&s_key_guard, ev == BSP_BTN_RELEASE, esp_timer_get_time())) return;
    if (!s_input_ready || !s_input_queue) return;
    const input_event_t input = { .btn = btn, .event = ev };
    (void)xQueueSend(s_input_queue, &input, 0);
}

static void storage_init(void) {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        err = nvs_flash_erase() == ESP_OK ? nvs_flash_init() : ESP_FAIL;
    }
    s_nvs_ok = err == ESP_OK && nvs_open("app", NVS_READWRITE, &s_nvs) == ESP_OK;
    if (!s_nvs_ok) ESP_LOGW(TAG, "存储不可用，数据不会保存");
}

void app_main(void) {
    if (esp_sleep_get_wakeup_causes() & (1u << ESP_SLEEP_WAKEUP_GPIO)) {
        key_guard_arm(&s_key_guard, esp_timer_get_time(), KEY_GUARD_MAX_US);
    }
    bsp_i2c_init();
    if (bsp_display_init() != ESP_OK || !bsp_lvgl_init()) {
        ESP_LOGE(TAG, "显示初始化失败，无法继续");
        return;
    }
    storage_init();
    s_input_queue = xQueueCreate(8, sizeof(input_event_t));
    if (!s_input_queue) return;
    if (bsp_button_init(on_key, NULL) != ESP_OK) {
        ESP_LOGE(TAG, "按键初始化失败");
    } else if (s_key_guard.armed) {
        key_guard_sync_released(&s_key_guard, bsp_button_read_mv() >= BSP_BTN_MV_RELEASED_MIN);
    }
    if (bsp_audio_init() == ESP_OK) {
        (void)bsp_audio_sleep();
        s_beep_queue = xQueueCreate(8, sizeof(beep_t));
        if (s_beep_queue && xTaskCreate(beep_task, "beep", 3072, NULL, 4, NULL) != pdPASS) {
            vQueueDelete(s_beep_queue);
            s_beep_queue = NULL;
        }
    }
    s_battery_ok = bsp_battery_init() == ESP_OK;

    if (!bsp_lvgl_lock(1000)) return;
    lv_obj_t *screen = lv_screen_active();
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    app_init(screen);
    s_battery = lv_label_create(lv_layer_top());
    lv_obj_set_style_text_font(s_battery, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_battery, lv_color_hex(0x9AA5A0), 0);
    lv_label_set_text(s_battery, "--");
    lv_obj_align(s_battery, LV_ALIGN_TOP_RIGHT, -26, 12);
    bsp_lvgl_unlock();
    bsp_display_backlight(BRIGHT_FULL);

    if (xTaskCreate(app_task, "app", 6144, NULL, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "应用任务创建失败");
        return;
    }
    s_input_ready = true;
}
