// main/app.c —— 占位小工具：按上/下键计数。生成新工具时整个替换本文件。
#include "app.h"

static lv_obj_t *s_count;
static int s_value;

void app_init(lv_obj_t *screen) {
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x14211D), 0);
    s_count = lv_label_create(screen);
    lv_obj_set_style_text_font(s_count, &app_font_20, 0);
    lv_obj_set_style_text_color(s_count, lv_color_hex(0xF4EFE3), 0);
    lv_label_set_text(s_count, "计数 0");
    lv_obj_center(s_count);
}

void app_key(app_key_t key, app_event_t event) {
    if (event != APP_CLICK || key == APP_KEY_OK) return;
    s_value += key == APP_KEY_UP ? 1 : -1;
    lv_label_set_text_fmt(s_count, "计数 %d", s_value);
}

void app_tick(uint32_t now_ms) { (void)now_ms; }
