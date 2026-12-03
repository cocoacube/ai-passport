// main/app.c —— 习惯打卡器：4 个内置习惯，掉电保存，满十次庆祝。
#include "app.h"

#define COL_BG        0x0E1620u
#define COL_CARD      0x1A2531u
#define COL_CARD_SEL  0x24364Bu
#define COL_CARD_CONF 0x3A2428u
#define COL_BORDER    0x1A2531u
#define COL_TEXT      0xEEF4FAu
#define COL_MUTED     0x8FA2B4u
#define COL_TRACK     0x2A3A4Au
#define COL_WARN      0xFF6B6Bu
#define COL_GOLD      0xFFD166u
#define COL_GOLD_TEXT 0x2A1F00u

static const char *const s_names[4] = {"喝水", "阅读", "运动", "早睡"};
static const char *const s_keys[4] = {"habit0", "habit1", "habit2", "habit3"};
static const uint32_t s_accent[4] = {0x4FC3F7u, 0x81C784u, 0xFFB74Du, 0xBA68C8u};

static uint32_t s_count[4];
static lv_obj_t *s_cards[4];
static lv_obj_t *s_name_lbl[4];
static lv_obj_t *s_count_lbl[4];
static lv_obj_t *s_bar[4];
static lv_obj_t *s_prog[4];

static lv_obj_t *s_footer;
static lv_obj_t *s_banner;

static int s_sel;
static bool s_confirm;
static int s_confirm_sel;
static bool s_banner_on;
static uint32_t s_banner_end;
static uint32_t s_now;

static void update_card(int i) {
    uint32_t v = s_count[i] % 10u;
    lv_label_set_text_fmt(s_count_lbl[i], "%u", (unsigned)s_count[i]);
    lv_label_set_text_fmt(s_prog[i], "%u/10", (unsigned)v);
    lv_bar_set_value(s_bar[i], (int32_t)v, LV_ANIM_OFF);
}

static void update_cards(void) {
    for (int i = 0; i < 4; i++) {
        bool sel = (i == s_sel);
        bool conf = s_confirm && (i == s_confirm_sel);
        lv_color_t bg = lv_color_hex(conf ? COL_CARD_CONF : (sel ? COL_CARD_SEL : COL_CARD));
        lv_color_t border = lv_color_hex(conf ? COL_WARN : (sel ? s_accent[i] : COL_BORDER));
        lv_color_t name_col = lv_color_hex(conf ? COL_WARN : (sel ? s_accent[i] : COL_TEXT));

        lv_obj_set_style_bg_color(s_cards[i], bg, 0);
        lv_obj_set_style_border_color(s_cards[i], border, 0);
        lv_obj_set_style_text_color(s_name_lbl[i], name_col, 0);
    }
}

static void update_footer(void) {
    if (s_confirm) {
        lv_label_set_text(s_footer, "再按确认，其他取消");
        lv_obj_set_style_text_color(s_footer, lv_color_hex(COL_WARN), 0);
    } else {
        lv_label_set_text(s_footer, "短按打卡，长按清零");
        lv_obj_set_style_text_color(s_footer, lv_color_hex(COL_MUTED), 0);
    }
}

static void celebrate(int i) {
    app_beep(880, 110);
    app_beep(1320, 160);
    lv_label_set_text_fmt(s_banner, "恭喜%s满十次", s_names[i]);
    lv_obj_remove_flag(s_banner, LV_OBJ_FLAG_HIDDEN);
    s_banner_on = true;
    s_banner_end = s_now + 1600u;
}

static void habit_inc(int i) {
    if (s_count[i] == 0xFFFFFFFFu) return;
    s_count[i]++;
    app_save(s_keys[i], s_count[i]);
    update_card(i);
    if (s_count[i] % 10u == 0) celebrate(i);
}

static void habit_reset(int i) {
    if (s_count[i] == 0) return;
    s_count[i] = 0;
    app_save(s_keys[i], 0);
    update_card(i);
}

static void select_habit(int delta) {
    int next = (s_sel + delta + 4) % 4;
    if (next == s_sel) return;
    s_sel = next;
    update_cards();
}

static void make_card(lv_obj_t *parent, int i) {
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, 208, 52);
    lv_obj_set_pos(card, 16, 68 + i * 56);
    lv_obj_set_style_radius(card, 12, 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(card, 2, 0);
    lv_obj_set_style_pad_all(card, 0, 0);
    lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    s_cards[i] = card;

    lv_obj_t *name = lv_label_create(card);
    lv_obj_set_style_text_font(name, &app_font_20, 0);
    lv_obj_set_style_text_color(name, lv_color_hex(COL_TEXT), 0);
    lv_label_set_text(name, s_names[i]);
    lv_obj_set_pos(name, 12, 4);
    s_name_lbl[i] = name;

    lv_obj_t *cnt = lv_label_create(card);
    lv_obj_set_style_text_font(cnt, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(cnt, lv_color_hex(COL_TEXT), 0);
    lv_obj_set_style_text_align(cnt, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_width(cnt, 80);
    lv_label_set_text(cnt, "0");
    lv_obj_align(cnt, LV_ALIGN_TOP_RIGHT, -34, 2);
    s_count_lbl[i] = cnt;

    lv_obj_t *unit = lv_label_create(card);
    lv_obj_set_style_text_font(unit, &app_font_20, 0);
    lv_obj_set_style_text_color(unit, lv_color_hex(COL_MUTED), 0);
    lv_label_set_text(unit, "次");
    lv_obj_align(unit, LV_ALIGN_TOP_RIGHT, -12, 2);

    lv_obj_t *bar = lv_bar_create(card);
    lv_obj_set_size(bar, 130, 8);
    lv_obj_set_pos(bar, 12, 32);
    lv_bar_set_range(bar, 0, 10);
    lv_bar_set_value(bar, 0, LV_ANIM_OFF);
    lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, lv_color_hex(COL_TRACK), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(bar, lv_color_hex(s_accent[i]), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_INDICATOR);
    s_bar[i] = bar;

    lv_obj_t *prog = lv_label_create(card);
    lv_obj_set_style_text_font(prog, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(prog, lv_color_hex(COL_MUTED), 0);
    lv_obj_set_style_text_align(prog, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_width(prog, 52);
    lv_label_set_text(prog, "0/10");
    lv_obj_align(prog, LV_ALIGN_TOP_RIGHT, -12, 27);
    s_prog[i] = prog;
}

void app_init(lv_obj_t *screen) {
    s_sel = 0;
    s_confirm = false;
    s_confirm_sel = 0;
    s_banner_on = false;
    s_banner_end = 0;
    s_now = 0;

    lv_obj_set_style_bg_color(screen, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    for (int i = 0; i < 4; i++) {
        s_count[i] = app_load(s_keys[i], 0);
    }

    lv_obj_t *title = lv_label_create(screen);
    lv_obj_set_style_text_font(title, &app_font_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(COL_TEXT), 0);
    lv_label_set_text(title, "习惯打卡");
    lv_obj_set_pos(title, 16, 6);

    s_banner = lv_label_create(screen);
    lv_obj_set_size(s_banner, 208, 28);
    lv_obj_set_pos(s_banner, 16, 34);
    lv_obj_set_style_text_font(s_banner, &app_font_20, 0);
    lv_obj_set_style_text_color(s_banner, lv_color_hex(COL_GOLD_TEXT), 0);
    lv_obj_set_style_text_align(s_banner, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_color(s_banner, lv_color_hex(COL_GOLD), 0);
    lv_obj_set_style_bg_opa(s_banner, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_banner, 10, 0);
    lv_obj_set_style_pad_top(s_banner, 2, 0);
    lv_label_set_text(s_banner, "恭喜满十次");
    lv_obj_add_flag(s_banner, LV_OBJ_FLAG_HIDDEN);

    for (int i = 0; i < 4; i++) {
        make_card(screen, i);
    }

    s_footer = lv_label_create(screen);
    lv_obj_set_style_text_font(s_footer, &app_font_20, 0);
    lv_obj_set_style_text_color(s_footer, lv_color_hex(COL_MUTED), 0);
    lv_obj_set_style_text_align(s_footer, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(s_footer, 208);
    lv_obj_set_pos(s_footer, 16, 294);

    update_cards();
    update_footer();
    for (int i = 0; i < 4; i++) {
        update_card(i);
    }
}

void app_key(app_key_t key, app_event_t event) {
    if (s_confirm) {
        if (event == APP_PRESS) return;
        if (key == APP_KEY_OK) {
            int target = s_confirm_sel;
            s_confirm = false;
            habit_reset(target);
            update_footer();
            update_cards();
        } else {
            s_confirm = false;
            update_footer();
            update_cards();
        }
        return;
    }

    if (event == APP_CLICK) {
        if (key == APP_KEY_UP) {
            select_habit(-1);
        } else if (key == APP_KEY_DOWN) {
            select_habit(1);
        } else {
            habit_inc(s_sel);
        }
    } else if (event == APP_LONG && key == APP_KEY_OK) {
        s_confirm = true;
        s_confirm_sel = s_sel;
        update_footer();
        update_cards();
    }
}

void app_tick(uint32_t now_ms) {
    s_now = now_ms;
    if (s_banner_on && (int32_t)(now_ms - s_banner_end) >= 0) {
        s_banner_on = false;
        lv_obj_add_flag(s_banner, LV_OBJ_FLAG_HIDDEN);
    }
}
