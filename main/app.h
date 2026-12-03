// main/app.h —— 小工具与模板之间的唯一接口。小工具只写 main/app.c。
//
// 模板负责：屏幕、按键、背光、声音、掉电保存、右上角电量。
// app_* 回调都由模板在同一个任务里、持有 LVGL 锁时调用：可直接操作 lv_* 对象，
// 不得阻塞、延时、创建任务或自行加锁。
#pragma once

#include "lvgl.h"
#include <stdbool.h>
#include <stdint.h>

// 中文字体，20px。只含 app.c 字符串字面量里出现过的汉字与标点，由脚本自动生成。
LV_FONT_DECLARE(app_font_20);
// 另外可用（仅 ASCII）：lv_font_montserrat_14 / lv_font_montserrat_20 / lv_font_montserrat_48

typedef enum { APP_KEY_UP = 0, APP_KEY_DOWN, APP_KEY_OK } app_key_t;
typedef enum { APP_PRESS = 0, APP_CLICK, APP_LONG } app_event_t;  // 按下瞬间 / 短按 / 长按

// ---- 由 main/app.c 实现 ----
void app_init(lv_obj_t *screen);                  // 开机一次：创建界面
void app_key(app_key_t key, app_event_t event);   // 按键
void app_tick(uint32_t now_ms);                   // 约每 50ms 一次，now_ms 为开机毫秒数

// ---- 模板提供，可在回调里调用，均不阻塞 ----
void app_beep(int freq_hz, int duration_ms);            // 排队播放一声，100..4000Hz，最长 1000ms
uint32_t app_random(uint32_t bound);                    // 0..bound-1
uint32_t app_load(const char *key, uint32_t fallback);  // 读掉电保存的数，key 最长 15 个 ASCII 字符
void app_save(const char *key, uint32_t value);         // 保存；只在数据变化时调用，勿在 tick 里反复写
