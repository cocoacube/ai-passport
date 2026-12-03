// main/pomodoro_core.c —— 番茄钟状态机实现，契约见头文件。
#include "pomodoro_core.h"

#define MINUTE_MS (60LL * 1000)

void pomo_init(pomo_t *p) {
    *p = (pomo_t){ .state = POMO_READY, .phase = POMO_FOCUS,
                   .focus_minutes = POMO_FOCUS_DEFAULT };
}

int64_t pomo_total_ms(const pomo_t *p) {
    if (p->phase == POMO_FOCUS) return p->focus_minutes * MINUTE_MS;
    // 休息阶段必然发生在至少完成一轮之后，所以 completed 不为 0。
    const bool is_long = p->completed % POMO_ROUNDS_PER_LONG == 0;
    return (is_long ? POMO_LONG_BREAK_MINUTES : POMO_BREAK_MINUTES) * MINUTE_MS;
}

int64_t pomo_remaining_ms(const pomo_t *p, int64_t now_ms) {
    int64_t left = 0;
    switch (p->state) {
    case POMO_READY:   left = pomo_total_ms(p); break;
    case POMO_RUNNING: left = p->end_ms - now_ms; break;
    case POMO_PAUSED:  left = p->remain_ms; break;
    case POMO_DONE:    left = 0; break;
    }
    return left > 0 ? left : 0;
}

// 从 now 开始计时 duration_ms。
static void start(pomo_t *p, int64_t now_ms, int64_t duration_ms) {
    p->end_ms = now_ms + duration_ms;
    p->state = POMO_RUNNING;
}

void pomo_press_ok(pomo_t *p, int64_t now_ms) {
    switch (p->state) {
    case POMO_READY:
        start(p, now_ms, pomo_total_ms(p));
        break;
    case POMO_RUNNING:
        // 已到点但 tick 尚未处理：留给 tick 结算，避免暂停出 0 秒的状态。
        if (now_ms >= p->end_ms) break;
        p->remain_ms = p->end_ms - now_ms;
        p->state = POMO_PAUSED;
        break;
    case POMO_PAUSED:
        start(p, now_ms, p->remain_ms);
        break;
    case POMO_DONE:
        if (p->phase == POMO_FOCUS) {
            p->phase = POMO_BREAK;
            start(p, now_ms, pomo_total_ms(p));
        } else {
            pomo_reset(p);
        }
        break;
    }
}

bool pomo_adjust(pomo_t *p, int direction) {
    if (p->state != POMO_READY) return false;
    int minutes = p->focus_minutes + (direction > 0 ? 1 : -1) * POMO_FOCUS_STEP_MINUTES;
    if (minutes < POMO_FOCUS_MIN_MINUTES || minutes > POMO_FOCUS_MAX_MINUTES) return false;
    p->focus_minutes = minutes;
    return true;
}

void pomo_reset(pomo_t *p) {
    p->state = POMO_READY;
    p->phase = POMO_FOCUS;
}

bool pomo_tick(pomo_t *p, int64_t now_ms) {
    if (p->state != POMO_RUNNING || now_ms < p->end_ms) return false;
    p->state = POMO_DONE;
    if (p->phase == POMO_FOCUS) p->completed++;
    return true;
}
