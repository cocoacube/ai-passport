// main/main.c —— Yoooov 番茄钟：初始化、按键分发、界面、提示音与背光策略。
//
// 按键：确定短按=开始/暂停/继续/下一步；确定长按=重置；上/下=准备时调整专注时长。
// 任务模型：按键回调只入队；app_task 独占状态机，并在持有 LVGL 锁时更新控件。
#include "bsp_audio.h"
#include "bsp_battery.h"
#include "bsp_button.h"
#include "bsp_display.h"
#include "bsp_i2c.h"
#include "bsp_pins.h"
#include "key_guard.h"
#include "pomodoro_core.h"
#include "lvgl.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

LV_FONT_DECLARE(app_font_20);

static const char *TAG = "pomodoro";

#define COLOR_BG     0x14211D  // 深绿黑底
#define COLOR_TRACK  0x2B3D36  // 圆环底轨
#define COLOR_TEXT   0xF4EFE3  // 主文字
#define COLOR_MUTED  0x9DB0A6  // 次要文字
#define COLOR_FOCUS  0xFF7A45  // 专注强调色
#define COLOR_BREAK  0x5CC8A1  // 休息强调色

#define POLL_MS          200                // 没有按键时的刷新周期
#define DIM_AFTER_MS     (30LL * 1000)      // 无操作多久后调暗
#define OFF_AFTER_MS     (120LL * 1000)     // 未计时且无操作多久后关背光
#define BATTERY_EVERY_MS (30LL * 1000)      // 电量读取周期
#define BRIGHT_FULL      80
#define BRIGHT_DIM       10
#define KEY_GUARD_MAX_US (10LL * 1000 * 1000)

typedef struct {
    bsp_btn_t btn;
    bsp_btn_ev_t event;
} input_event_t;

static pomo_t s_pomo;                 // 只由 app_task 访问
static QueueHandle_t s_input_queue;   // 按键回调 → app_task
static volatile bool s_input_ready;   // 界面就绪前丢弃按键
static key_guard_t s_key_guard;       // 见 key_guard.h
static bool s_audio_ok;               // 音频可缺省：失败时只是没有提示音
static bool s_battery_ok;             // 电量可缺省：失败时显示 "--"

// 控件在开机时创建一次，永不删除；访问须持有 LVGL 锁。
static lv_obj_t *s_title, *s_battery, *s_arc, *s_time, *s_state, *s_rounds, *s_hint;

static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }

// 创建一个居中标签；调用方持有 LVGL 锁。
static lv_obj_t *label_create(const lv_font_t *font, uint32_t color, lv_align_t align,
                              int x, int y) {
    lv_obj_t *label = lv_label_create(lv_screen_active());
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(label, "");
    lv_obj_align(label, align, x, y);
    return label;
}

// 构建唯一的应用页面。屏幕四角有 30px 圆角遮罩，边缘文字需内缩。
static void ui_build(void) {
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(COLOR_BG), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    s_title = label_create(&app_font_20, COLOR_TEXT, LV_ALIGN_TOP_LEFT, 26, 14);
    s_battery = label_create(&lv_font_montserrat_14, COLOR_MUTED, LV_ALIGN_TOP_RIGHT, -26, 18);

    s_arc = lv_arc_create(screen);
    lv_obj_set_size(s_arc, 188, 188);
    lv_obj_align(s_arc, LV_ALIGN_CENTER, 0, -10);
    lv_arc_set_rotation(s_arc, 270);
    lv_arc_set_bg_angles(s_arc, 0, 360);
    lv_arc_set_range(s_arc, 0, 1000);
    lv_obj_remove_style(s_arc, NULL, LV_PART_KNOB);
    lv_obj_remove_flag(s_arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(s_arc, 10, LV_PART_MAIN);
    lv_obj_set_style_arc_width(s_arc, 10, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(s_arc, lv_color_hex(COLOR_TRACK), LV_PART_MAIN);

    s_time = label_create(&lv_font_montserrat_48, COLOR_TEXT, LV_ALIGN_CENTER, 0, -18);
    s_state = label_create(&app_font_20, COLOR_MUTED, LV_ALIGN_CENTER, 0, 24);
    s_rounds = label_create(&app_font_20, COLOR_TEXT, LV_ALIGN_BOTTOM_MID, 0, -44);
    s_hint = label_create(&app_font_20, COLOR_MUTED, LV_ALIGN_BOTTOM_MID, 0, -14);
}

// 按状态机刷新控件。仅在内容变化时调用，避免每 200ms 重绘圆环。
static void ui_refresh(int64_t now) {
    static const char *const STATE[] = { "准备", "进行中", "已暂停", "完成" };
    static const char *const HINT[] = { "上下键调整时间", "确定键暂停", "长按确定键重置",
                                        "按确定键继续" };
    const bool is_focus = s_pomo.phase == POMO_FOCUS;
    const int64_t remain = pomo_remaining_ms(&s_pomo, now);
    const int seconds = (int)((remain + 999) / 1000);  // 向上取整，00:00 恰好是结束

    if (!bsp_lvgl_lock(500)) return;
    lv_label_set_text(s_title, is_focus ? "专注" : "休息");
    lv_label_set_text_fmt(s_time, "%02d:%02d", seconds / 60, seconds % 60);
    lv_label_set_text(s_state, STATE[s_pomo.state]);
    lv_label_set_text(s_hint, HINT[s_pomo.state]);
    lv_label_set_text_fmt(s_rounds, "已完成 %u 轮", (unsigned)s_pomo.completed);
    lv_obj_set_style_arc_color(s_arc, lv_color_hex(is_focus ? COLOR_FOCUS : COLOR_BREAK),
                               LV_PART_INDICATOR);
    lv_arc_set_value(s_arc, (int)(remain * 1000 / pomo_total_ms(&s_pomo)));
    bsp_lvgl_unlock();
}

// 读电量并更新右上角；I2C 读取放在 LVGL 锁之外。
static void battery_refresh(void) {
    const int soc = s_battery_ok ? bsp_battery_soc() : -1;
    if (!bsp_lvgl_lock(500)) return;
    if (soc < 0) lv_label_set_text(s_battery, "--");
    else         lv_label_set_text_fmt(s_battery, "%d%%", soc);
    bsp_lvgl_unlock();
}

// 播放三声提示音，阻塞约 1 秒；只在 app_task 调用。codec 平时休眠以省电。
static void beep(void) {
    enum { RATE = 16000, CHUNK = 160, HALF_PERIOD = 9 };  // 16000/(2*9) ≈ 889 Hz
    static int16_t pcm[CHUNK];
    if (!s_audio_ok || bsp_audio_wake() != ESP_OK) return;
    if (bsp_audio_set_format(RATE, 16, 1) == ESP_OK) {
        bsp_audio_set_volume(60);
        int phase = 0;
        // 每声 150ms 响 + 150ms 静；每块 10ms。
        for (int chunk = 0; chunk < 90; chunk++) {
            const bool on = chunk % 30 < 15;
            for (int i = 0; i < CHUNK; i++, phase++) {
                pcm[i] = !on ? 0 : ((phase / HALF_PERIOD) % 2 ? 5000 : -5000);
            }
            if (bsp_audio_write(pcm, sizeof(pcm)) != ESP_OK) break;
        }
        vTaskDelay(pdMS_TO_TICKS(100));  // 等 DMA 中的尾音播完
    }
    if (bsp_audio_sleep() != ESP_OK) ESP_LOGW(TAG, "codec 休眠失败");
}

// 处理一个按键事件。
static void handle_input(const input_event_t *in, int64_t now) {
    if (in->btn == BSP_BTN_OK) {
        if (in->event == BSP_BTN_CLICK) pomo_press_ok(&s_pomo, now);
        else if (in->event == BSP_BTN_LONG) pomo_reset(&s_pomo);
    } else if (in->event == BSP_BTN_CLICK) {
        (void)pomo_adjust(&s_pomo, in->btn == BSP_BTN_UP ? 1 : -1);
    }
}

// 应用主循环：处理按键、推进计时、按需重绘、管理背光。
static void app_task(void *arg) {
    (void)arg;
    int64_t last_input = now_ms();
    int64_t next_battery = 0;
    int shown_second = -1;
    int brightness = BRIGHT_FULL;
    bool swallow = false;  // 背光熄灭时的那次按键只负责亮屏，直到松手

    for (;;) {
        input_event_t in;
        bool dirty = false;
        const bool got = xQueueReceive(s_input_queue, &in, pdMS_TO_TICKS(POLL_MS)) == pdTRUE;
        int64_t now = now_ms();
        if (got) {
            last_input = now;
            if (in.event == BSP_BTN_PRESS) swallow = brightness == 0;
            else if (!swallow) {
                handle_input(&in, now);
                dirty = true;
            }
        }

        const bool finished = pomo_tick(&s_pomo, now);
        if (finished) last_input = now;  // 到点亮屏

        int target = BRIGHT_FULL;
        if (now - last_input > OFF_AFTER_MS && s_pomo.state != POMO_RUNNING) target = 0;
        else if (now - last_input > DIM_AFTER_MS) target = BRIGHT_DIM;
        if (target != brightness) {
            brightness = target;
            bsp_display_backlight((uint8_t)brightness);
        }

        const int second = (int)((pomo_remaining_ms(&s_pomo, now) + 999) / 1000);
        if (dirty || finished || second != shown_second) {
            shown_second = second;
            ui_refresh(now);
        }
        if (now >= next_battery) {
            next_battery = now + BATTERY_EVERY_MS;
            battery_refresh();
        }
        if (finished) {
            beep();
        }
    }
}

// 按键回调运行在共享 esp_timer 任务：只入队，不阻塞。
static void on_key(bsp_btn_t btn, bsp_btn_ev_t ev, void *user) {
    (void)user;
    // 守卫必须先于就绪判断，否则初始化期间的松手事件会被丢掉（见 key_guard.h）。
    if (key_guard_consume(&s_key_guard, ev == BSP_BTN_RELEASE, esp_timer_get_time())) return;
    if (!s_input_ready || !s_input_queue) return;
    const input_event_t input = { .btn = btn, .event = ev };
    (void)xQueueSend(s_input_queue, &input, 0);
}

void app_main(void) {
    ESP_LOGI(TAG, "Yoooov 番茄钟启动");
    if (esp_sleep_get_wakeup_causes() & (1u << ESP_SLEEP_WAKEUP_GPIO)) {
        key_guard_arm(&s_key_guard, esp_timer_get_time(), KEY_GUARD_MAX_US);
    }
    bsp_i2c_init();
    if (bsp_display_init() != ESP_OK || !bsp_lvgl_init()) {
        ESP_LOGE(TAG, "显示初始化失败，无法继续");
        return;
    }

    pomo_init(&s_pomo);
    s_input_queue = xQueueCreate(8, sizeof(input_event_t));
    if (!s_input_queue) {
        ESP_LOGE(TAG, "按键队列创建失败");
        return;
    }
    if (bsp_button_init(on_key, NULL) != ESP_OK) {
        ESP_LOGE(TAG, "按键初始化失败");
    } else if (s_key_guard.armed) {
        key_guard_sync_released(&s_key_guard, bsp_button_read_mv() >= BSP_BTN_MV_RELEASED_MIN);
    }
    s_audio_ok = bsp_audio_init() == ESP_OK;
    if (s_audio_ok && bsp_audio_sleep() != ESP_OK) ESP_LOGW(TAG, "codec 休眠失败");
    s_battery_ok = bsp_battery_init() == ESP_OK;

    if (!bsp_lvgl_lock(1000)) {
        ESP_LOGE(TAG, "LVGL 锁超时");
        return;
    }
    ui_build();
    bsp_lvgl_unlock();
    ui_refresh(now_ms());
    bsp_display_backlight(BRIGHT_FULL);

    if (xTaskCreate(app_task, "pomodoro", 4096, NULL, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "应用任务创建失败");
        return;
    }
    s_input_ready = true;
    ESP_LOGI(TAG, "就绪：audio=%d battery=%d", s_audio_ok, s_battery_ok);
}
