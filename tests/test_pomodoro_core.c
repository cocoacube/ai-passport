// Host tests for the pomodoro state machine (no ESP-IDF / LVGL).
#undef NDEBUG
#include "pomodoro_core.h"
#include <assert.h>
#include <stdio.h>

#define MIN 60000LL

static void finish(pomo_t *p, int64_t *now) {
    *now += pomo_remaining_ms(p, *now);
    assert(pomo_tick(p, *now));
    assert(!pomo_tick(p, *now));  // reported exactly once
}

int main(void) {
    pomo_t p;
    int64_t now = 1000;
    pomo_init(&p);
    assert(p.state == POMO_READY && pomo_remaining_ms(&p, now) == 25 * MIN);

    // Adjustment is clamped to 5..60 minutes.
    for (int i = 0; i < 50; i++) pomo_adjust(&p, 1);
    assert(p.focus_minutes == 60 && !pomo_adjust(&p, 1));
    for (int i = 0; i < 50; i++) pomo_adjust(&p, -1);
    assert(p.focus_minutes == 5 && !pomo_adjust(&p, -1));

    // Paused time does not count; adjustment is locked while active.
    pomo_press_ok(&p, now);
    assert(p.state == POMO_RUNNING && !pomo_adjust(&p, 1));
    now += 2 * MIN;
    pomo_press_ok(&p, now);
    assert(p.state == POMO_PAUSED && !pomo_adjust(&p, 1));
    now += 100 * MIN;
    assert(!pomo_tick(&p, now) && pomo_remaining_ms(&p, now) == 3 * MIN);
    pomo_press_ok(&p, now);
    assert(p.state == POMO_RUNNING && !pomo_tick(&p, now + 3 * MIN - 1));

    // OK pressed after the deadline but before tick must not pause at zero.
    pomo_press_ok(&p, now + 3 * MIN);
    assert(p.state == POMO_RUNNING);
    finish(&p, &now);
    assert(p.state == POMO_DONE && p.completed == 1 && pomo_remaining_ms(&p, now) == 0);

    // Breaks are short, except after every fourth focus round.
    for (uint32_t round = 1; round <= 8; round++) {
        assert(p.completed == round);
        pomo_press_ok(&p, now);
        assert(p.phase == POMO_BREAK && p.state == POMO_RUNNING);
        assert(pomo_total_ms(&p) == (round % 4 == 0 ? 15 : 5) * MIN);
        finish(&p, &now);
        assert(p.completed == round);  // a break is not a focus round
        pomo_press_ok(&p, now);
        assert(p.state == POMO_READY && p.phase == POMO_FOCUS);
        pomo_press_ok(&p, now);
        finish(&p, &now);
    }

    // Reset keeps completed rounds and the chosen duration.
    pomo_press_ok(&p, now);
    pomo_reset(&p);
    assert(p.state == POMO_READY && p.phase == POMO_FOCUS);
    assert(p.completed == 9 && p.focus_minutes == 5);
    puts("pomodoro core: PASS");
    return 0;
}
