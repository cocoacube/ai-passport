#include "app.h"

#define COL_BG      lv_color_hex(0x0E1A26)
#define COL_TEXT    lv_color_hex(0xEEF4F7)
#define COL_MUTED   lv_color_hex(0x8FA6B8)
#define COL_ACCENT  lv_color_hex(0x4FC3D9)
#define COL_GREEN   lv_color_hex(0x48D18C)
#define COL_RED     lv_color_hex(0xFF6B7A)
#define COL_CARD    lv_color_hex(0x172635)
#define COL_LINE    lv_color_hex(0x2A4154)
#define COL_SEL_BG  lv_color_hex(0x1E4654)
#define COL_OK_BG   lv_color_hex(0x1C4634)
#define COL_NO_BG   lv_color_hex(0x4A232A)

enum { QUIZ_COUNT = 10, OPT_COUNT = 3 };

typedef struct {
    const char *q;
    const char *opt[OPT_COUNT];
    uint8_t correct;
} question_t;

static const question_t k_questions[QUIZ_COUNT] = {
    {"太阳从哪个方向升起", {"西方", "东方", "北方"}, 1},
    {"水在多少摄氏度结冰", {"零度", "五十度", "一百度"}, 0},
    {"哪种动物是哺乳动物", {"鲨鱼", "青蛙", "鲸"}, 2},
    {"植物光合作用靠什么", {"月光", "阳光", "灯光"}, 1},
    {"地球围绕什么转动", {"太阳", "月亮", "火星"}, 0},
    {"哪种材料容易导电", {"木棒", "铜丝", "塑料"}, 1},
    {"人体呼吸需要什么", {"二氧化碳", "氮气", "氧气"}, 2},
    {"月亮本身会发光吗", {"会", "不会", "有时会"}, 1},
    {"哪个是可再生资源", {"煤", "石油", "风"}, 2},
    {"声音在哪里传播最快", {"空气", "真空", "钢铁"}, 2},
};

static const char *const k_prefix[OPT_COUNT] = {"一、", "二、", "三、"};

typedef enum { ST_QUIZ, ST_FEEDBACK, ST_DONE } state_t;
enum { ROW_NORMAL, ROW_SELECTED, ROW_CORRECT, ROW_WRONG };

static lv_obj_t *s_title;
static lv_obj_t *s_progress;
static lv_obj_t *s_divider;
static lv_obj_t *s_question;
static lv_obj_t *s_status;
static lv_obj_t *s_rows[OPT_COUNT];
static lv_obj_t *s_opts[OPT_COUNT];
static lv_obj_t *s_hint;

static lv_obj_t *s_done_title;
static lv_obj_t *s_score_cap;
static lv_obj_t *s_score_num;
static lv_obj_t *s_hi_cap;
static lv_obj_t *s_hi_num;
static lv_obj_t *s_record;

static state_t s_state;
static int s_order[QUIZ_COUNT];
static int s_index;
static int s_sel;
static int s_score;
static uint32_t s_high;
static bool s_new_record;

static lv_obj_t *make_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color) {
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, color, 0);
    return label;
}

static void set_hidden(lv_obj_t *obj, bool hidden) {
    if (hidden) lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

static void set_row_mode(int i, int mode) {
    lv_obj_t *row = s_rows[i];
    lv_color_t bg = COL_CARD;
    lv_color_t border = COL_LINE;

    switch (mode) {
        case ROW_SELECTED: bg = COL_SEL_BG; border = COL_ACCENT; break;
        case ROW_CORRECT:  bg = COL_OK_BG;  border = COL_GREEN;  break;
        case ROW_WRONG:    bg = COL_NO_BG;  border = COL_RED;    break;
        default: break;
    }

    lv_obj_set_style_bg_color(row, bg, 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(row, border, 0);
    lv_obj_set_style_border_width(row, 2, 0);
    lv_obj_set_style_border_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(row, 10, 0);
}

static void build_order(void) {
    for (int i = 0; i < QUIZ_COUNT; i++) s_order[i] = i;
    for (int i = QUIZ_COUNT - 1; i > 0; i--) {
        int j = (int)app_random((uint32_t)(i + 1));
        int tmp = s_order[i];
        s_order[i] = s_order[j];
        s_order[j] = tmp;
    }
}

static void show_quiz(bool on) {
    set_hidden(s_title, !on);
    set_hidden(s_progress, !on);
    set_hidden(s_divider, !on);
    set_hidden(s_question, !on);
    set_hidden(s_status, !on);
    for (int i = 0; i < OPT_COUNT; i++) set_hidden(s_rows[i], !on);
}

static void show_score(bool on) {
    set_hidden(s_done_title, !on);
    set_hidden(s_score_cap, !on);
    set_hidden(s_score_num, !on);
    set_hidden(s_hi_cap, !on);
    set_hidden(s_hi_num, !on);
    set_hidden(s_record, !(on && s_new_record));
}

static void apply_question(void) {
    const question_t *q = &k_questions[s_order[s_index]];

    lv_label_set_text_fmt(s_progress, "%d/%d", s_index + 1, QUIZ_COUNT);
    lv_label_set_text(s_question, q->q);

    for (int i = 0; i < OPT_COUNT; i++) {
        lv_label_set_text_fmt(s_opts[i], "%s%s", k_prefix[i], q->opt[i]);
        set_row_mode(i, i == s_sel ? ROW_SELECTED : ROW_NORMAL);
    }

    lv_label_set_text(s_status, "请选择答案");
    lv_obj_set_style_text_color(s_status, COL_MUTED, 0);
    lv_label_set_text(s_hint, "上下键选择，确定提交");
    lv_obj_set_style_text_color(s_hint, COL_MUTED, 0);
}

static void start_game(void) {
    build_order();
    s_index = 0;
    s_sel = 0;
    s_score = 0;
    s_new_record = false;
    s_state = ST_QUIZ;

    show_score(false);
    show_quiz(true);
    apply_question();
}

static void finish_game(void) {
    s_state = ST_DONE;
    s_new_record = false;

    if (s_score > (int)s_high) {
        s_high = (uint32_t)s_score;
        s_new_record = true;
        app_save("quiz_hi", s_high);
    }

    show_quiz(false);
    lv_label_set_text_fmt(s_score_num, "%d/%d", s_score, QUIZ_COUNT);
    lv_obj_align(s_score_num, LV_ALIGN_TOP_MID, 0, 112);
    lv_label_set_text_fmt(s_hi_num, "%d/%d", (int)s_high, QUIZ_COUNT);
    lv_obj_align(s_hi_num, LV_ALIGN_TOP_MID, 0, 210);
    show_score(true);

    lv_label_set_text(s_hint, "确定键再来一次");
    lv_obj_set_style_text_color(s_hint, COL_MUTED, 0);

    if (s_new_record) {
        app_beep(1319, 100);
        app_beep(1760, 160);
    } else {
        app_beep(880, 120);
    }
}

static void submit_answer(void) {
    const question_t *q = &k_questions[s_order[s_index]];
    bool ok = (s_sel == (int)q->correct);

    if (ok) s_score++;

    for (int i = 0; i < OPT_COUNT; i++) {
        if (i == (int)q->correct) set_row_mode(i, ROW_CORRECT);
        else if (i == s_sel) set_row_mode(i, ROW_WRONG);
        else set_row_mode(i, ROW_NORMAL);
    }
    lv_label_set_text_fmt(s_opts[q->correct], "正确为%s", q->opt[q->correct]);

    if (ok) {
        lv_label_set_text(s_status, "回答正确");
        lv_obj_set_style_text_color(s_status, COL_GREEN, 0);
        app_beep(1047, 80);
        app_beep(1568, 130);
    } else {
        lv_label_set_text(s_status, "回答错误");
        lv_obj_set_style_text_color(s_status, COL_RED, 0);
        app_beep(196, 260);
    }

    lv_label_set_text(s_hint, "确定键继续");
    s_state = ST_FEEDBACK;
}

static void next_question(void) {
    if (s_index + 1 >= QUIZ_COUNT) {
        finish_game();
        return;
    }
    s_index++;
    s_sel = 0;
    s_state = ST_QUIZ;
    apply_question();
}

void app_init(lv_obj_t *screen) {
    lv_obj_set_style_bg_color(screen, COL_BG, 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    s_title = make_label(screen, &app_font_20, COL_TEXT);
    lv_label_set_text(s_title, "科学答题");
    lv_obj_set_pos(s_title, 16, 36);

    s_progress = make_label(screen, &lv_font_montserrat_20, COL_MUTED);
    lv_label_set_text(s_progress, "1/10");
    lv_obj_set_width(s_progress, 60);
    lv_obj_set_style_text_align(s_progress, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(s_progress, 164, 36);

    s_divider = lv_obj_create(screen);
    lv_obj_set_size(s_divider, 208, 2);
    lv_obj_set_pos(s_divider, 16, 62);
    lv_obj_set_style_bg_color(s_divider, COL_LINE, 0);
    lv_obj_set_style_bg_opa(s_divider, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_divider, 0, 0);
    lv_obj_set_style_radius(s_divider, 1, 0);
    lv_obj_set_style_pad_all(s_divider, 0, 0);
    lv_obj_remove_flag(s_divider, LV_OBJ_FLAG_SCROLLABLE);

    s_question = make_label(screen, &app_font_20, COL_TEXT);
    lv_obj_set_width(s_question, 208);
    lv_label_set_long_mode(s_question, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_line_space(s_question, 2, 0);
    lv_obj_set_pos(s_question, 16, 72);

    s_status = make_label(screen, &app_font_20, COL_MUTED);
    lv_obj_set_width(s_status, 208);
    lv_obj_set_style_text_align(s_status, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_status, 16, 108);

    static const int row_y[OPT_COUNT] = {142, 188, 234};
    for (int i = 0; i < OPT_COUNT; i++) {
        lv_obj_t *row = lv_obj_create(screen);
        lv_obj_set_size(row, 208, 40);
        lv_obj_set_pos(row, 16, row_y[i]);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        s_rows[i] = row;

        s_opts[i] = make_label(row, &app_font_20, COL_TEXT);
        lv_obj_align(s_opts[i], LV_ALIGN_LEFT_MID, 14, 0);
        set_row_mode(i, ROW_NORMAL);
    }

    s_hint = make_label(screen, &app_font_20, COL_MUTED);
    lv_obj_set_width(s_hint, 208);
    lv_obj_set_style_text_align(s_hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_hint, 16, 282);

    s_done_title = make_label(screen, &app_font_20, COL_TEXT);
    lv_label_set_text(s_done_title, "答题结束");
    lv_obj_align(s_done_title, LV_ALIGN_TOP_MID, 0, 44);

    s_score_cap = make_label(screen, &app_font_20, COL_MUTED);
    lv_label_set_text(s_score_cap, "本次得分");
    lv_obj_align(s_score_cap, LV_ALIGN_TOP_MID, 0, 84);

    s_score_num = make_label(screen, &lv_font_montserrat_48, COL_ACCENT);
    lv_label_set_text(s_score_num, "0/10");
    lv_obj_align(s_score_num, LV_ALIGN_TOP_MID, 0, 112);

    s_hi_cap = make_label(screen, &app_font_20, COL_MUTED);
    lv_label_set_text(s_hi_cap, "历史最高");
    lv_obj_align(s_hi_cap, LV_ALIGN_TOP_MID, 0, 184);

    s_hi_num = make_label(screen, &lv_font_montserrat_20, COL_TEXT);
    lv_label_set_text(s_hi_num, "0/10");
    lv_obj_align(s_hi_num, LV_ALIGN_TOP_MID, 0, 210);

    s_record = make_label(screen, &app_font_20, COL_GREEN);
    lv_label_set_text(s_record, "新纪录");
    lv_obj_align(s_record, LV_ALIGN_TOP_MID, 0, 242);

    s_high = app_load("quiz_hi", 0);
    if (s_high > (uint32_t)QUIZ_COUNT) s_high = (uint32_t)QUIZ_COUNT;

    start_game();
}

void app_key(app_key_t key, app_event_t event) {
    if (event != APP_CLICK) return;

    switch (s_state) {
        case ST_QUIZ:
            if (key == APP_KEY_UP) {
                s_sel = (s_sel + OPT_COUNT - 1) % OPT_COUNT;
                for (int i = 0; i < OPT_COUNT; i++) {
                    set_row_mode(i, i == s_sel ? ROW_SELECTED : ROW_NORMAL);
                }
            } else if (key == APP_KEY_DOWN) {
                s_sel = (s_sel + 1) % OPT_COUNT;
                for (int i = 0; i < OPT_COUNT; i++) {
                    set_row_mode(i, i == s_sel ? ROW_SELECTED : ROW_NORMAL);
                }
            } else {
                submit_answer();
            }
            break;

        case ST_FEEDBACK:
            if (key == APP_KEY_OK) next_question();
            break;

        case ST_DONE:
            if (key == APP_KEY_OK) start_game();
            break;
    }
}

void app_tick(uint32_t now_ms) {
    (void)now_ms;
}
