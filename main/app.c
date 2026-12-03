// app.c —— 躲避陨石：五条跑道，上下换道，躲过加分，撞到结束。
#include "app.h"

#define SCREEN_W 240
#define SCREEN_H 320
#define LANE_COUNT 5
#define LANE_LEFT 16
#define LANE_RIGHT 224
#define METEOR_SIZE 22
#define SHIP_W 24
#define SHIP_H 20
#define SHIP_Y 252
#define SPAWN_Y 40
#define PASS_Y (SHIP_Y + SHIP_H + 6)
#define MAX_METEORS 6

#define COL_BG      0x0E1626u
#define COL_LINE    0x1E2D42u
#define COL_TEXT    0xEAF2F8u
#define COL_DIM     0x8FA6B8u
#define COL_ACCENT  0x4FD1C5u
#define COL_ACCENT2 0x2C7BE5u
#define COL_METEOR  0xE8843Cu
#define COL_METEOR2 0xB4522Au
#define COL_DANGER  0xFF6B6Bu

typedef struct {
    lv_obj_t *obj;
    float y;
    int lane;
    bool active;
} meteor_t;

enum { ST_START, ST_PLAY, ST_PAUSE, ST_OVER };

static lv_obj_t *s_page_start;
static lv_obj_t *s_page_game;
static lv_obj_t *s_page_over;
static lv_obj_t *s_start_best_val;
static lv_obj_t *s_score_val;
static lv_obj_t *s_ship;
static lv_obj_t *s_pause_overlay;
static lv_obj_t *s_over_score_val;
static lv_obj_t *s_over_best_val;
static lv_obj_t *s_new_record;
static meteor_t s_meteors[MAX_METEORS];

static int s_state = ST_START;
static int s_ship_lane = 2;
static int s_score = 0;
static uint32_t s_best = 0;
static uint32_t s_last_ms = 0;
static uint32_t s_spawn_acc = 0;
static bool s_reset_time = true;

static int lane_cx(int lane) {
    return LANE_LEFT + (LANE_RIGHT - LANE_LEFT) * (2 * lane + 1) / (2 * LANE_COUNT);
}

static int lane_edge(int i) {
    return LANE_LEFT + (LANE_RIGHT - LANE_LEFT) * i / LANE_COUNT;
}

static lv_obj_t *ui_page(lv_obj_t *parent) {
    lv_obj_t *p = lv_obj_create(parent);
    lv_obj_set_size(p, SCREEN_W, SCREEN_H);
    lv_obj_set_pos(p, 0, 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(p, 0, 0);
    lv_obj_set_style_pad_all(p, 0, 0);
    lv_obj_set_style_radius(p, 0, 0);
    lv_obj_remove_flag(p, LV_OBJ_FLAG_SCROLLABLE);
    return p;
}

static lv_obj_t *ui_box(lv_obj_t *parent, int w, int h, uint32_t color, int radius) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static lv_obj_t *ui_label(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t color) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_label_set_text(l, text);
    return l;
}

static void ui_finish_meteor(lv_obj_t *m) {
    lv_obj_set_style_bg_grad_color(m, lv_color_hex(COL_METEOR2), 0);
    lv_obj_set_style_bg_grad_dir(m, LV_GRAD_DIR_VER, 0);
}

static void ui_finish_ship(lv_obj_t *s) {
    lv_obj_set_style_bg_grad_color(s, lv_color_hex(COL_ACCENT2), 0);
    lv_obj_set_style_bg_grad_dir(s, LV_GRAD_DIR_VER, 0);
    lv_obj_t *c = ui_box(s, 8, 5, 0xEAF6FFu, 2);
    lv_obj_align(c, LV_ALIGN_TOP_MID, 0, 4);
}

static void build_start(lv_obj_t *screen) {
    s_page_start = ui_page(screen);

    lv_obj_t *title = ui_label(s_page_start, "躲避陨石", &app_font_20, COL_TEXT);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 72);

    lv_obj_t *bar = ui_box(s_page_start, 48, 3, COL_ACCENT, 1);
    lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, 104);

    lv_obj_t *sub = ui_label(s_page_start, "五条跑道 上下切换", &app_font_20, COL_DIM);
    lv_obj_set_width(sub, 208);
    lv_label_set_long_mode(sub, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(sub, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(sub, LV_ALIGN_TOP_MID, 0, 124);

    lv_obj_t *best_lbl = ui_label(s_page_start, "最高分", &app_font_20, COL_DIM);
    lv_obj_set_pos(best_lbl, 68, 176);
    s_start_best_val = ui_label(s_page_start, "0", &lv_font_montserrat_20, COL_ACCENT);
    lv_obj_set_pos(s_start_best_val, 136, 176);

    lv_obj_t *deco_ship = ui_box(s_page_start, SHIP_W, SHIP_H, COL_ACCENT, 7);
    ui_finish_ship(deco_ship);
    lv_obj_set_pos(deco_ship, lane_cx(2) - SHIP_W / 2, 222);

    lv_obj_t *m1 = ui_box(s_page_start, 12, 12, COL_METEOR, 6);
    ui_finish_meteor(m1);
    lv_obj_set_pos(m1, 36, 54);

    lv_obj_t *m2 = ui_box(s_page_start, 8, 8, COL_METEOR, 4);
    ui_finish_meteor(m2);
    lv_obj_set_pos(m2, 198, 66);

    lv_obj_t *m3 = ui_box(s_page_start, 6, 6, COL_METEOR, 3);
    ui_finish_meteor(m3);
    lv_obj_set_pos(m3, 52, 158);

    lv_obj_t *hint = ui_label(s_page_start, "按确定开始", &app_font_20, COL_DIM);
    lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -8);
}

static void build_game(lv_obj_t *screen) {
    s_page_game = ui_page(screen);

    for (int i = 1; i < LANE_COUNT; i++) {
        lv_obj_t *ln = ui_box(s_page_game, 1, 232, COL_LINE, 0);
        lv_obj_set_pos(ln, lane_edge(i), 46);
    }

    lv_obj_t *score_lbl = ui_label(s_page_game, "得分", &app_font_20, COL_DIM);
    lv_obj_set_pos(score_lbl, 16, 8);
    s_score_val = ui_label(s_page_game, "0", &lv_font_montserrat_20, COL_TEXT);
    lv_obj_set_pos(s_score_val, 62, 8);

    s_ship = ui_box(s_page_game, SHIP_W, SHIP_H, COL_ACCENT, 7);
    ui_finish_ship(s_ship);
    lv_obj_set_pos(s_ship, lane_cx(s_ship_lane) - SHIP_W / 2, SHIP_Y);

    for (int i = 0; i < MAX_METEORS; i++) {
        lv_obj_t *m = ui_box(s_page_game, METEOR_SIZE, METEOR_SIZE, COL_METEOR, METEOR_SIZE / 2);
        ui_finish_meteor(m);
        lv_obj_add_flag(m, LV_OBJ_FLAG_HIDDEN);
        s_meteors[i].obj = m;
        s_meteors[i].y = 0.0f;
        s_meteors[i].lane = 0;
        s_meteors[i].active = false;
    }

    lv_obj_t *hint = ui_label(s_page_game, "上左 下右 确定暂停", &app_font_20, COL_DIM);
    lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -8);

    s_pause_overlay = ui_box(s_page_game, SCREEN_W, 280, 0x070C14u, 0);
    lv_obj_set_pos(s_pause_overlay, 0, 40);
    lv_obj_set_style_bg_opa(s_pause_overlay, LV_OPA_70, 0);

    lv_obj_t *pt = ui_label(s_pause_overlay, "已暂停", &app_font_20, COL_TEXT);
    lv_obj_align(pt, LV_ALIGN_TOP_MID, 0, 88);

    lv_obj_t *ph = ui_label(s_pause_overlay, "按确定继续", &app_font_20, COL_DIM);
    lv_obj_align(ph, LV_ALIGN_BOTTOM_MID, 0, -8);

    lv_obj_add_flag(s_pause_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_page_game, LV_OBJ_FLAG_HIDDEN);
}

static void build_over(lv_obj_t *screen) {
    s_page_over = ui_page(screen);

    lv_obj_t *title = ui_label(s_page_over, "游戏结束", &app_font_20, COL_TEXT);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 50);

    lv_obj_t *bar = ui_box(s_page_over, 48, 3, COL_DANGER, 1);
    lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, 82);

    lv_obj_t *sl = ui_label(s_page_over, "本局得分", &app_font_20, COL_DIM);
    lv_obj_align(sl, LV_ALIGN_TOP_MID, 0, 98);

    s_over_score_val = ui_label(s_page_over, "0", &lv_font_montserrat_48, COL_TEXT);
    lv_obj_set_width(s_over_score_val, 200);
    lv_obj_set_style_text_align(s_over_score_val, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_over_score_val, LV_ALIGN_TOP_MID, 0, 120);

    lv_obj_t *best_lbl = ui_label(s_page_over, "最高分", &app_font_20, COL_DIM);
    lv_obj_set_pos(best_lbl, 68, 186);
    s_over_best_val = ui_label(s_page_over, "0", &lv_font_montserrat_20, COL_ACCENT);
    lv_obj_set_pos(s_over_best_val, 136, 186);

    s_new_record = ui_label(s_page_over, "新纪录", &app_font_20, COL_ACCENT);
    lv_obj_align(s_new_record, LV_ALIGN_TOP_MID, 0, 218);
    lv_obj_add_flag(s_new_record, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *hint = ui_label(s_page_over, "按确定重开", &app_font_20, COL_DIM);
    lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -8);

    lv_obj_add_flag(s_page_over, LV_OBJ_FLAG_HIDDEN);
}

static void set_page(lv_obj_t *p, bool visible) {
    if (visible) lv_obj_remove_flag(p, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(p, LV_OBJ_FLAG_HIDDEN);
}

static void update_ship(void) {
    lv_obj_set_pos(s_ship, lane_cx(s_ship_lane) - SHIP_W / 2, SHIP_Y);
}

static void update_score(void) {
    lv_label_set_text_fmt(s_score_val, "%d", s_score);
}

static uint32_t spawn_interval_ms(void) {
    int v = 950 - s_score * 12;
    if (v < 330) v = 330;
    return (uint32_t)v;
}

static float fall_speed(void) {
    float v = 90.0f + (float)s_score * 5.0f;
    if (v > 260.0f) v = 260.0f;
    return v;
}

static void spawn_meteor(void) {
    for (int i = 0; i < MAX_METEORS; i++) {
        if (s_meteors[i].active) continue;
        int lane = (int)app_random(LANE_COUNT);
        s_meteors[i].active = true;
        s_meteors[i].lane = lane;
        s_meteors[i].y = (float)SPAWN_Y;
        lv_obj_set_pos(s_meteors[i].obj, lane_cx(lane) - METEOR_SIZE / 2, SPAWN_Y);
        lv_obj_remove_flag(s_meteors[i].obj, LV_OBJ_FLAG_HIDDEN);
        return;
    }
}

static void start_game(void) {
    s_score = 0;
    s_ship_lane = 2;
    s_spawn_acc = 500;
    s_reset_time = true;
    for (int i = 0; i < MAX_METEORS; i++) {
        s_meteors[i].active = false;
        s_meteors[i].y = 0.0f;
        lv_obj_add_flag(s_meteors[i].obj, LV_OBJ_FLAG_HIDDEN);
    }
    update_ship();
    update_score();
    set_page(s_page_start, false);
    set_page(s_page_over, false);
    set_page(s_page_game, true);
    lv_obj_add_flag(s_pause_overlay, LV_OBJ_FLAG_HIDDEN);
    s_state = ST_PLAY;
    app_beep(880, 70);
}

static void pause_game(void) {
    s_state = ST_PAUSE;
    lv_obj_move_foreground(s_pause_overlay);
    lv_obj_remove_flag(s_pause_overlay, LV_OBJ_FLAG_HIDDEN);
    app_beep(600, 60);
}

static void resume_game(void) {
    s_state = ST_PLAY;
    lv_obj_add_flag(s_pause_overlay, LV_OBJ_FLAG_HIDDEN);
    s_reset_time = true;
    app_beep(820, 60);
}

static void game_over(void) {
    s_state = ST_OVER;
    bool record = (uint32_t)s_score > s_best;
    if (record) {
        s_best = (uint32_t)s_score;
        app_save("best", s_best);
        lv_label_set_text_fmt(s_start_best_val, "%u", (unsigned)s_best);
    }
    lv_label_set_text_fmt(s_over_score_val, "%d", s_score);
    lv_label_set_text_fmt(s_over_best_val, "%u", (unsigned)s_best);
    if (record) lv_obj_remove_flag(s_new_record, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(s_new_record, LV_OBJ_FLAG_HIDDEN);
    set_page(s_page_game, false);
    set_page(s_page_over, true);
    app_beep(240, 320);
}

void app_init(lv_obj_t *screen) {
    lv_obj_set_style_bg_color(screen, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    s_best = app_load("best", 0);

    build_start(screen);
    build_game(screen);
    build_over(screen);

    lv_label_set_text_fmt(s_start_best_val, "%u", (unsigned)s_best);

    s_state = ST_START;
    s_ship_lane = 2;
    s_score = 0;
    s_spawn_acc = 0;
    s_reset_time = true;
}

void app_key(app_key_t key, app_event_t event) {
    if (event != APP_PRESS) return;

    switch (s_state) {
    case ST_START:
        if (key == APP_KEY_OK) start_game();
        break;

    case ST_PLAY:
        if (key == APP_KEY_UP) {
            if (s_ship_lane > 0) {
                s_ship_lane--;
                update_ship();
                app_beep(1100, 20);
            }
        } else if (key == APP_KEY_DOWN) {
            if (s_ship_lane < LANE_COUNT - 1) {
                s_ship_lane++;
                update_ship();
                app_beep(1100, 20);
            }
        } else {
            pause_game();
        }
        break;

    case ST_PAUSE:
        if (key == APP_KEY_OK) resume_game();
        break;

    case ST_OVER:
        if (key == APP_KEY_OK) start_game();
        break;

    default:
        break;
    }
}

void app_tick(uint32_t now_ms) {
    if (s_state != ST_PLAY) {
        s_last_ms = now_ms;
        return;
    }
    if (s_reset_time) {
        s_last_ms = now_ms;
        s_reset_time = false;
        return;
    }

    uint32_t dt = now_ms - s_last_ms;
    s_last_ms = now_ms;
    if (dt == 0) return;
    if (dt > 250) dt = 250;

    s_spawn_acc += dt;
    uint32_t interval = spawn_interval_ms();
    if (s_spawn_acc >= interval) {
        s_spawn_acc -= interval;
        spawn_meteor();
    }

    float step = fall_speed() * (float)dt / 1000.0f;
    int gained = 0;

    for (int i = 0; i < MAX_METEORS; i++) {
        meteor_t *m = &s_meteors[i];
        if (!m->active) continue;

        float prev = m->y;
        m->y += step;

        if (m->lane == s_ship_lane &&
            prev < (float)(SHIP_Y + SHIP_H) &&
            m->y + (float)METEOR_SIZE > (float)(SHIP_Y + 3)) {
            game_over();
            return;
        }

        if (m->y > (float)PASS_Y) {
            m->active = false;
            lv_obj_add_flag(m->obj, LV_OBJ_FLAG_HIDDEN);
            gained++;
        } else {
            lv_obj_set_pos(m->obj, lane_cx(m->lane) - METEOR_SIZE / 2, (int)m->y);
        }
    }

    if (gained > 0) {
        s_score += gained;
        update_score();
    }
}
