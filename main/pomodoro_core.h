// main/pomodoro_core.h —— 番茄钟状态机（纯逻辑，不依赖 ESP-IDF / LVGL，可在主机测试）。
//
// 时间一律由调用方传入单调毫秒时钟 now_ms；运行中只保存结束时刻，
// 因此刷新变慢或任务被延迟都不会累积误差。非线程安全，只由应用任务访问。
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define POMO_FOCUS_MIN_MINUTES   5   // 专注时长下限（分钟）
#define POMO_FOCUS_MAX_MINUTES   60  // 专注时长上限（分钟）
#define POMO_FOCUS_STEP_MINUTES  5   // 上/下键每次调整量（分钟）
#define POMO_FOCUS_DEFAULT       25  // 默认专注时长（分钟）
#define POMO_BREAK_MINUTES       5   // 短休息（分钟）
#define POMO_LONG_BREAK_MINUTES  15  // 长休息（分钟）
#define POMO_ROUNDS_PER_LONG     4   // 每完成几轮专注进入一次长休息

typedef enum { POMO_READY = 0, POMO_RUNNING, POMO_PAUSED, POMO_DONE } pomo_state_t;
typedef enum { POMO_FOCUS = 0, POMO_BREAK } pomo_phase_t;

typedef struct {
    pomo_state_t state;
    pomo_phase_t phase;
    int focus_minutes;   // 当前设定的专注时长
    uint32_t completed;  // 本次开机已完成的专注轮数（不落盘）
    int64_t end_ms;      // 仅 RUNNING 有效：本阶段结束时刻
    int64_t remain_ms;   // 仅 PAUSED 有效：暂停时的剩余时间
} pomo_t;

// 恢复到默认时长、零轮次的准备状态。
void pomo_init(pomo_t *p);
// 确定键短按：准备→运行，运行→暂停，暂停→继续，专注完成→开始休息，休息完成→准备。
void pomo_press_ok(pomo_t *p, int64_t now_ms);
// 上/下键：仅在准备状态调整专注时长，返回是否有变化。
bool pomo_adjust(pomo_t *p, int direction);
// 确定键长按：放弃当前阶段，回到准备状态；已完成轮数保留。
void pomo_reset(pomo_t *p);
// 周期调用；本次调用使阶段结束时返回 true（每个阶段只返回一次）。
bool pomo_tick(pomo_t *p, int64_t now_ms);
// 当前阶段总时长与剩余时间，单位毫秒；剩余时间不为负。
int64_t pomo_total_ms(const pomo_t *p);
int64_t pomo_remaining_ms(const pomo_t *p, int64_t now_ms);
