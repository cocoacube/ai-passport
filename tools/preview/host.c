// Runs main/app.c on a PC against stubbed services, presses keys and writes shot-N.ppm (240x320).
// Script characters: U D O = short press, L = long OK, t<ms> = wait, s = screenshot.
#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 240
#define H 320

static uint8_t s_frame[W * H * 2];
static uint8_t s_buf[W * H * 2] __attribute__((aligned(64)));
static uint32_t s_now = 1000, s_rng = 12345;
static char s_keys[32][16];
static uint32_t s_values[32];
static int s_count;

static uint32_t tick(void) { return s_now; }

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels) {
    int width = area->x2 - area->x1 + 1;
    for (int y = area->y1; y <= area->y2; y++, pixels += width * 2)
        memcpy(s_frame + (y * W + area->x1) * 2, pixels, (size_t)width * 2);
    lv_display_flush_ready(display);
}

void app_beep(int freq_hz, int duration_ms) { (void)freq_hz; (void)duration_ms; }

uint32_t app_random(uint32_t bound) {
    s_rng = s_rng * 1103515245u + 12345u;
    return bound ? (s_rng >> 16) % bound : 0;
}

static int slot(const char *key) {
    for (int i = 0; i < s_count; i++)
        if (!strncmp(s_keys[i], key, 15)) return i;
    return -1;
}

uint32_t app_load(const char *key, uint32_t fallback) {
    int i = slot(key);
    return i < 0 ? fallback : s_values[i];
}

void app_save(const char *key, uint32_t value) {
    int i = slot(key);
    if (i < 0) {
        if (s_count == 32) return;
        i = s_count++;
        snprintf(s_keys[i], sizeof s_keys[i], "%s", key);
    }
    s_values[i] = value;
}

static void run(uint32_t ms) {
    for (uint32_t end = s_now + ms; s_now < end;) {
        s_now += 50;
        app_tick(s_now);
        lv_timer_handler();
    }
}

static void press(app_key_t key, app_event_t event, uint32_t held_ms) {
    app_key(key, APP_PRESS);
    run(held_ms);
    app_key(key, event);
    run(50);
}

static void shot(int number) {
    char name[24];
    snprintf(name, sizeof name, "shot-%d.ppm", number);
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(NULL);
    FILE *file = fopen(name, "wb");
    if (!file) exit(1);
    fprintf(file, "P6 %d %d 255\n", W, H);
    for (int i = 0; i < W * H; i++) {
        unsigned v = s_frame[i * 2] | (unsigned)s_frame[i * 2 + 1] << 8;
        fputc((int)((v >> 11) * 255 / 31), file);
        fputc((int)((v >> 5 & 63) * 255 / 63), file);
        fputc((int)((v & 31) * 255 / 31), file);
    }
    fclose(file);
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    lv_init();
    lv_tick_set_cb(tick);
    lv_display_t *display = lv_display_create(W, H);
    lv_display_set_buffers(display, s_buf, NULL, sizeof s_buf, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    lv_obj_t *screen = lv_screen_active();
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    app_init(screen);
    lv_obj_t *battery = lv_label_create(lv_layer_top());
    lv_obj_set_style_text_font(battery, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(battery, lv_color_hex(0x9AA5A0), 0);
    lv_label_set_text(battery, "86%");
    lv_obj_align(battery, LV_ALIGN_TOP_RIGHT, -26, 12);
    run(100);
    int shots = 0;
    for (char *p = argv[1]; *p;) {
        char c = *p++;
        if (c == 'U') press(APP_KEY_UP, APP_CLICK, 100);
        else if (c == 'D') press(APP_KEY_DOWN, APP_CLICK, 100);
        else if (c == 'O') press(APP_KEY_OK, APP_CLICK, 100);
        else if (c == 'L') press(APP_KEY_OK, APP_LONG, 500);
        else if (c == 't') run((uint32_t)strtoul(p, &p, 10));
        else if (c == 's') shot(shots++);
    }
    return 0;
}
