#include "app.h"
#include "phone.h"
#include "esp_random.h"
#include <time.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#define PINK ((uint32_t[]){0xff70ba, 0x78d5ff, 0xffbb60, 0x81ff9a}[app.prefs.theme])
#define FG 0xfff6fb
#define MUTED 0xb5b7d1
#define PANEL ((uint32_t[]){0x221f34, 0x11283a, 0x30291f, 0x102618}[app.prefs.theme])
#define MINT 0x7be6d2
enum {
    PREV = 100,
    NEXT,
    BRIGHT_DOWN,
    BRIGHT_UP,
    SLEEP_LEN,
    STYLE,
    COLOR,
    FX,
    MODE,
    ECO,
    QUIET,
    AUDIO,
    RADIO,
    REST,
    PHONE,
    PLAY,
    SKIP,
    REWIND,
    UP,
    DOWN,
    ANSWER,
    REJECT,
    DISMISS,
    START,
    RESET,
    PLUS,
    MINUS,
    SHUTTER,
    CLICK,
    RIGHTCLICK,
    SCROLLUP,
    SCROLLDOWN,
    ROLL,
    OTHER,
    FEED,
    DRINK,
    SNOOZE,
    CELL = 200
};
static lv_obj_t *root, *value, *detail, *ball, *bar;
static page_t target;
static bool rebuild, held, find_phone, stopwatch, work_session = true, grid_done, alarm, game_wait;
static int page_no, selected, minutes = 5, goal = 6000, rounds, board[9], score, roll = 1;
static uint32_t paused_focus, paused_timer;
static uint32_t start_ms, watch_ms, focus_end, timer_end, alert_end, noise_at, game_at, refresh_at, best;
static int tx, ty, ox, oy, moved;
static uint32_t press, stop_find;
static char reason[84], track[168], caller[80];
static uint32_t uid;
static float bx, by;
static const char *styles[] = {"Классика", "Круглые", "Кошачьи", "Кубики", "Визор", "Луна"};
static const char *colors[] = {"Роза", "Лёд",    "Мята", "Янтарь", "Сирень",
                               "Снег", "Коралл", "Лайм", "Неон",   "Закат"};
static const char *modes[] = {"Обычный", "Экономия", "Максимум"};
static const char *radios[] = {"Выкл", "Android", "Пульт"};
static const char *titles[LAST] = {"Пуглик",    "Меню",       "Телефон",   "Часы",       "Фокус",  "Таймер",
                                   "Шаги",      "Шумомер",    "Настройки", "Батарея",    "Связь",  "Музыка",
                                   "Сообщения", "Погода",     "Дыхание",   "Секундомер", "Игры",   "Реакция",
                                   "Кубик",     "Монетка",    "Фонарик",   "Эмоции",     "Наклон", "Крестики",
                                   "Камера",    "Система",    "Забота",    "Цель",       "Сигнал", "Глаза",
                                   "Пульт",     "Стиль",      "Лабиринт",  "Сердечки",   "Шар 8",  "Маршрут",
                                   "Календарь", "Будильники", "Ответ",     "Сообщение",  "История"};
static const page_t tiles[] = {MOBILE,  CLOCK,    LOOK,  POWER,  SETTINGS, MOODS,  STEP,  WEATHER,
                               ANDROID, MESSAGES, MUSIC, REMOTE, FOCUS,    TIMER,  WATCH, BREATH,
                               CARE,    SOUND,    GAMES, LAMP,   CAMERA,   THEMES, GOAL,  INFO};
static const char *extra_names[] = {"Поцелуй", "Подмигнул", "Хлопок",       "Искры",   "Смущение", "Дождик",
                                    "Пузыри",  "Вращение",  "Котик",        "Апчхи",   "Мороз",    "Жарко",
                                    "Песенка", "Хихиканье", "Прятки",       "Прыжки",  "Эврика",   "Икота",
                                    "Ниндзя",  "Конфетти",  "Чтение",       "Влюблён", "Орбита",   "Зевок",
                                    "Молния",  "Радуга",    "Проголодался", "Прищур",  "Бабочка",  "Сон"};
void pointer(int, int, int, int);
static void action(int);
static void clear_inbox(void);
static void time_local(struct tm *tm)
{
    time_t z = time(NULL) + app.zone * 60;
    gmtime_r(&z, tm);
}
static void set(lv_obj_t *obj, const char *s)
{
    if (obj && strcmp(lv_label_get_text(obj), s))
        lv_label_set_text(obj, s);
}
lv_obj_t *box(lv_obj_t *p, int x, int y, int w, int h, int radius, uint32_t color)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, h);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return o;
}
static lv_obj_t *text(const char *s, int y, int w, uint32_t color, bool large)
{
    lv_obj_t *l = lv_label_create(root);
    lv_obj_set_width(l, w);
    lv_obj_set_pos(l, (466 - w) / 2, y);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(l, large ? &lv_font_montserrat_48 : &manrope, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_label_set_text(l, s);
    return l;
}
static void chosen(lv_event_t *ev)
{
    action((intptr_t)lv_event_get_user_data(ev));
}
static void btn(const char *s, int x, int y, int width, int h, int id, bool accent)
{
    lv_obj_t *o = box(root, x, y, width, h, h / 2, accent ? PINK : PANEL);
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(o, lv_color_hex(0x935588), LV_STATE_PRESSED);
    lv_obj_add_event_cb(o, chosen, LV_EVENT_CLICKED, (void *)(intptr_t)id);
    lv_obj_t *l = lv_label_create(o);
    lv_obj_set_style_text_color(l, lv_color_hex(accent ? 0x260d20 : FG), 0);
    lv_obj_set_style_text_font(l, &manrope, 0);
    lv_label_set_text(l, s);
    lv_obj_center(l);
}
static void center(const char *s, int y, int id, bool accent)
{
    btn(s, 106, y, 254, 48, id, accent);
}
static void pair(const char *a, const char *b, int y, int id1, int id2)
{
    btn(a, 68, y, 160, 50, id1, false);
    btn(b, 238, y, 160, 50, id2, true);
}
static void arrows(int y)
{
    btn("<", 83, y, 68, 46, PREV, false);
    btn(">", 315, y, 68, 46, NEXT, false);
}
static void num(void)
{
    value = text("", 151, 360, FG, true);
    detail = text("", 223, 372, MUTED, false);
}
static unsigned remain(uint32_t end)
{
    return !end || due(now_ms(), end) ? 0 : (end - now_ms() + 999) / 1000;
}
#include "features.inc"
#include "games.inc"
static void render(void)
{
    if (scroll) {
        mode_pos = lv_obj_get_scroll_y(scroll);
        last_mode = app.page;
    }
    scroll = NULL;
    if (app.page == SOUND && target != SOUND)
        app.peak = 0;
    lv_obj_clean(root);
    lv_obj_set_style_bg_color(root, lv_color_black(), 0);
    value = detail = ball = bar = NULL;
    page_t p = app.page = target;
    settings_t s = app.prefs;
    rebuild = false;
    refresh_at = 0;
    char line[128];
    audio_notify();
    if (p == HOME) {
        eyes_init(root);
        if (s.dev)
            detail = text("", 345, 300, MINT, false);
        return;
    }
    if (p == LOOK || p == MOODS)
        eyes_init(root);
    if (p == MENU) {
        page_no %= s.layout == 2 ? 24 : 4;
        if (s.layout == 1) {
            btn("Домой", 158, 39, 150, 46, HOME, false);
            open_list();
            for (int i = 0; i < 24; i++)
                entry(titles[tiles[i]], tiles[i], i % 6 == 0);
            finish_list();
            return;
        }
        if (s.layout == 2) {
            text("Выбери приложение", 80, 330, MUTED, false);
            btn(titles[tiles[page_no]], 108, 183, 250, 100, tiles[page_no], true);
            arrows(325);
            btn("Домой", 158, 325, 150, 46, HOME, false);
            return;
        }
        if (s.layout == 3) {
            for (int i = 0; i < 6; i++) {
                float a = i * 1.04719755f;
                int id = tiles[page_no * 6 + i];
                btn(titles[id], 163 + 142 * sinf(a), 202 - 142 * cosf(a), 140, 62, id, i == 0);
            }
            btn("Домой", 174, 206, 118, 54, HOME, false);
            return;
        }
        snprintf(line, sizeof line, "Пуглик   %d / 4", page_no + 1);
        text(line, 44, 260, MUTED, false);
        for (int i = 0; i < 6; i++) {
            int id = tiles[page_no * 6 + i];
            btn(titles[id], 55 + i % 2 * 182, 110 + (i / 2) * 83, 174, 70, id, i == 0);
        }
        arrows(363);
        btn("Домой", 158, 363, 150, 46, HOME, false);
        return;
    }
    if (p == ALERT) {
        text("Пуглик", 85, 270, PINK, false);
        text(reason, 188, 350, FG, false);
        center("Понятно", 306, HOME, true);
        return;
    }
    if (p == LAMP)
        lv_obj_set_style_bg_color(root, lv_color_hex(bulbs[held_color]), 0);
    bool mobile = p == MUSIC || p == WEATHER || p == MESSAGES || p == CALENDAR || p == ALARMS ||
                  p == ANDROID || p == ROUTE || p == CAMERA || p == REMOTE;
    page_t back = mobile                                        ? MOBILE
                  : (p == REPLIES || p == DETAILS)              ? MESSAGES
                  : (p == SETTINGS || p == MOBILE || p == LAMP) ? HOME
                                                                : MENU;
    btn(back == MOBILE     ? "Телефон"
        : back == HOME     ? "Домой"
        : back == MESSAGES ? "К списку"
                           : "<  Меню",
        156, 24, 154, 48, back, false);
    if (p == TIMER)
        text(titles[p], 115, 220, PINK, false);
    if (p != MOODS && p != LOOK && p != LAMP && p != TIMER)
        text(titles[p], 85, 305, PINK, false);
    switch (p) {
    case CLOCK:
        if (s.theme == 2)
            show_dial();
        else
            num();
        center("Будильники", 350, ALARMS, false);
        break;
    case POWER:
        value = text("", 123, 350, FG, true);
        detail = text("", 190, 372, MUTED, false);
        center(app.usb ? "Зарядка в покое" : "Питание", 293, app.usb ? REST : MODE, true);
        center(modes[s.mode], 349, MODE, false);
        break;
    case SETTINGS:
        settings();
        break;
    case MOBILE:
        hub();
        break;
    case HISTORY:
        open_list();
        for (int i = 0; i < history_size; i++)
            entry(mood_name(clips[i]), -1, !i);
        finish_list();
        break;
    case THEMES:
        snprintf(line, sizeof line, "Тема  /  %s", skins[s.theme]);
        center(line, 155, SKIN, true);
        snprintf(line, sizeof line, "Меню  /  %s", layouts[s.layout]);
        center(line, 222, LAYOUT, false);
        center("Глаза", 289, LOOK, false);
        break;
    case LOOK:
        snprintf(line, sizeof line, "Стиль  /  %s", styles[s.style]);
        center(line, 85, STYLE, false);
        snprintf(line, sizeof line, "Цвет  /  %s", colors[s.color]);
        center(line, 318, COLOR, true);
        btn(s.fx ? "Эффекты вкл" : "Эффекты выкл", 142, 373, 182, 45, FX, false);
        break;
    case MOODS:
        react(&app.pet, selected, 3600000, now_ms());
        snprintf(line, sizeof line, "%d / %d", selected + 1, MOOD_COUNT);
        text(line, 88, 180, MUTED, false);
        arrows(340);
        btn("Случайно", 156, 340, 154, 48, OTHER, true);
        text(mood_name(selected), 397, 240, FG, false);
        break;
    case STEP:
    case GOAL:
        num();
        bar = box(root, 81, 263, 1, 7, 3, MINT);
        if (p == GOAL)
            pair("- 500", "+ 500", 310, MINUS, PLUS);
        else
            center("Цель", 315, GOAL, true);
        break;
    case WEATHER:
        value = text("", 160, 345, FG, false);
        detail = text("", 246, 355, MUTED, false);
        break;
    case ANDROID:
        value = text("", 130, 360, FG, false);
        detail = text("", 197, 355, MUTED, false);
        snprintf(line, sizeof line, "Bluetooth  /  %s", radios[s.radio]);
        center(line, 273, RADIO, true);
        center(find_phone ? "Остановить" : "Найти телефон", 332, PHONE, false);
        break;
    case MESSAGES:
        inbox_screen();
        break;
    case DETAILS:
        read_message();
        break;
    case REPLIES:
        replies();
        break;
    case ROUTE:
        box(root, 74, 129, 318, 64, 28, PANEL);
        detail = text("", 146, 302, MINT, false);
        value = text("", 215, 346, FG, false);
        lv_label_set_long_mode(value, LV_LABEL_LONG_DOT);
        lv_obj_set_height(value, 110);
        center("Телефон", 347, MOBILE, false);
        break;
    case CALENDAR:
    case ALARMS:
        phone_schedule();
        break;
    case MUSIC:
        value = text("", 135, 350, FG, false);
        lv_obj_set_height(value, 87);
        pair("Назад", "Дальше", 235, REWIND, SKIP);
        pair("Тише", "Громче", 294, DOWN, UP);
        center("Пуск / пауза", 354, PLAY, true);
        break;
    case REMOTE:
        pair("Назад", "Вперёд", 118, SLIDE_LEFT, SLIDE_RIGHT);
        text("Веди пальцем", 184, 340, MUTED, false);
        pair("Клик", "Правый", 238, CLICK, RIGHTCLICK);
        pair("Вверх", "Вниз", 298, SCROLLUP, SCROLLDOWN);
        center(drag ? "Отпустить" : "Перетаскивать", 356, DRAG, true);
        break;
    case FOCUS:
    case TIMER:
    case WATCH:
        num();
        if (p == TIMER) {
            lv_obj_t *arc = lv_arc_create(root);
            lv_obj_set_size(arc, 318, 318);
            lv_obj_set_pos(arc, 74, 78);
            lv_obj_set_style_arc_color(arc, lv_color_hex(PANEL), LV_PART_MAIN);
            lv_obj_set_style_bg_color(arc, lv_color_hex(PINK), LV_PART_KNOB);
            lv_arc_set_bg_angles(arc, 145, 35);
            lv_arc_set_range(arc, 1, 90);
            lv_arc_set_value(arc, minutes);
            lv_obj_set_style_arc_color(arc, lv_color_hex(PINK), LV_PART_INDICATOR);
            lv_obj_add_event_cb(arc, timer_drag, LV_EVENT_VALUE_CHANGED, NULL);
            btn("-", 144, 251, 80, 48, MINUS, false);
            btn("+", 242, 251, 80, 48, PLUS, false);
        }
        if (p == WATCH)
            center("Круг", 265, LAP, false);
        pair("Сброс",
             (p == FOCUS   ? focus_end != 0
              : p == TIMER ? timer_end != 0
                           : stopwatch)
                 ? "Пауза"
                 : "Старт",
             329, RESET, START);
        break;
    case BREATH:
        ball = box(root, 183, 178, 100, 100, 100, MINT);
        value = text("", 342, 265, FG, false);
        break;
    case CARE:
        show_care();
        break;
    case GAMES:
        open_list();
        {
            int games[] = {HEARTS, LABYRINTH, XO, ORACLE, COIN, DICE, REACTION, MAZE};
            for (int i = 0; i < 8; i++)
                entry(titles[games[i]], games[i], i == 0);
        }
        finish_list();
        break;
    case HEARTS:
        hearts_start();
        break;
    case LABYRINTH:
        maze_setup();
        break;
    case ORACLE:
        value = text("", 170, 330, FG, false);
        center("Спросить", 300, ROLL, true);
        break;
    case REACTION:
        num();
        center("Жми", 300, ROLL, true);
        break;
    case COIN:
    case DICE:
        value = text("", 164, 300, FG, p == DICE);
        center("Бросить", 289, ROLL, true);
        break;
    case XO:
        xo();
        break;
    case MAZE:
        bx = 233;
        by = 238;
        ball = box(root, 224, 229, 18, 18, 10, PINK);
        box(root, 122, 157, 30, 30, 15, MINT);
        detail = text("", 341, 300, FG, false);
        break;
    case SOUND:
        num();
        audio_notify();
        bar = box(root, 83, 292, 1, 10, 5, MINT);
        break;
    case INFO:
        value = text("", 146, 368, FG, false);
        detail = text("", 274, 350, MUTED, false);
        break;
    case CAMERA:
        text("Режим «Пульт» и камера на телефоне", 139, 305, MUTED, false);
        value = text("", 202, 300, FG, false);
        pair("Через 3 с", "Снимок", 290, SHOOT_DELAY, SHUTTER);
        center("Связь", 349, ANDROID, false);
        break;
    default:
        break;
    }
}

static bool won(void)
{
    static const int lines[][3] = {{0, 1, 2}, {3, 4, 5}, {6, 7, 8}, {0, 3, 6},
                                   {1, 4, 7}, {2, 5, 8}, {0, 4, 8}, {2, 4, 6}};
    for (int i = 0; i < 8; i++) {
        const int *l = lines[i];
        if (board[l[0]] && board[l[0]] == board[l[1]] && board[l[0]] == board[l[2]])
            return true;
    }
    for (int i = 0; i < 9; i++)
        if (!board[i])
            return false;
    return true;
}
void ui_wake(void)
{
    if (app.dark) {
        screen(true);
        react(&app.pet, PUG_EYE_WAKE, 1100, now_ms());
        app.charge_rest = false;
    }
    app.last_input = now_ms();
}
void go(page_t p)
{
    if (app.page == REMOTE && drag) {
        pointer(0, 0, 0, 0);
        drag = false;
    }
    if (app.page == SETTINGS && p != SETTINGS)
        persist();
    if (app.page == CAMERA)
        shutter_at = 0;
    if (app.page == MOBILE)
        confirm_forget = false;
    if (app.page == REPLIES)
        answer = -1;
    if (app.page == MENU && p != MENU)
        mode_pos = 0;
    if (p == HEARTS || p == MAZE)
        score = 0;
    if (app.page == ALERT) {
        alarm = false;
        gb_found();
    }
    if (app.page == MOODS && p != MOODS)
        react(&app.pet, MOOD_NEUTRAL, 0, now_ms());
    target = p;
    rebuild = true;
    held = false;
    app.last_input = now_ms();
}
static void action(int id)
{
    uint32_t now = now_ms();
    settings_t *s = &app.prefs;
    if (id < LAST) {
        if (id == CARE)
            care(3, 3);
        if (id == REACTION || id == MAZE)
            score = 0;
        if (id == REACTION) {
            game_wait = false;
            score = 0;
        }
        if (id == MOODS)
            selected = MOOD_KISS;
        go(id);
        return;
    }
    if (id >= CELL && id < CELL + 9) {
        if (!board[id - CELL] && !grid_done) {
            mark_cell(id - CELL, turn);
            grid_done = won();
            if (!grid_done && !together) {
                int pick = esp_random() % 9;
                while (board[pick])
                    pick = (pick + 1) % 9;
                mark_cell(pick, 2);
                grid_done = won();
                if (grid_done)
                    turn = 2;
            } else if (!grid_done)
                turn = 3 - turn;
            if (grid_done) {
                care(2, 12);
                chirp(820);
            }
            rebuild = true;
        }
        return;
    }
    if (id >= ROW && id < ROW + count) {
        cursor = id - ROW;
        go(DETAILS);
        return;
    }
    if (id >= PHRASE && id < PHRASE + 6) {
        answer = id - PHRASE;
        rebuild = true;
        return;
    }
    switch (id) {
    case SKIN:
        s->theme = (s->theme + 1) % 4;
        break;
    case LAYOUT:
        s->layout = (s->layout + 1) % 4;
        page_no = 0;
        break;
    case WAKE:
        s->no_lift ^= 1;
        break;
    case FLIP:
        s->no_flip ^= 1;
        break;
    case SHAKE:
        s->no_shake ^= 1;
        break;
    case PUFF:
        s->breath ^= 1;
        break;
    case BANG:
        s->noise ^= 1;
        break;
    case NOTIFS:
        s->no_notify ^= 1;
        if (s->no_notify) {
            clear_inbox();
        }
        break;
    case LOSS:
        s->no_loss ^= 1;
        break;
    case NAV_POP:
        s->no_nav ^= 1;
        break;
    case CLOCK_MOOD:
        s->no_clock ^= 1;
        break;
    case BAT_MOOD:
        s->no_bat ^= 1;
        break;
    case DEBUG:
        s->dev ^= 1;
        break;
    case REPLY:
        if (cursor < count && inbox[cursor].reply) {
            reply_failed = false;
            reply_to = inbox[cursor].id;
            answer = -1;
            go(REPLIES);
        }
        return;
    case CONFIRM:
        if (answer >= 0 && answer < 6 && cursor < count && inbox[cursor].reply && reply_to &&
            inbox[cursor].id == reply_to) {
            if (!gb_quick_reply(reply_to, phrases[answer])) {
                reply_failed = true;
                rebuild = true;
                return;
            }
            inbox[cursor].reply = false;
            chirp(860);
            go(MESSAGES);
        } else
            go(MOBILE);
        return;
    case CLEAR_LOCAL:
        clear_inbox();
        gb_clear_private();
        break;
    case FORGET:
        if (confirm_forget) {
            clear_inbox();
            gb_clear_private();
            reset_links();
            confirm_forget = false;
        } else
            confirm_forget = true;
        break;
    case TRAIN:
        care(2, 10);
        go(GAMES);
        return;
    case LAP:
        if (stopwatch) {
            memmove(laps + 1, laps, sizeof laps - sizeof *laps);
            laps[0] = watch_ms + now - start_ms - last_lap;
            last_lap += laps[0];
        }
        break;
    case TOGETHER:
        together = !together;
        restart_xo();
        break;
    case DRAG:
        drag = !drag;
        pointer(0, 0, 0, drag);
        break;
    case SLIDE_LEFT:
    case SLIDE_RIGHT:
        slide(id == SLIDE_RIGHT);
        return;
    case RETRY:
        break;
    case SHOOT_DELAY:
        if (s->radio == 2 && app.connected)
            shutter_at = now + 3000;
        return;
    case PREV:
    case NEXT:
    case OTHER: {
        int d = id == PREV ? -1 : 1;
        if (app.page == MOODS)
            selected = id == OTHER ? esp_random() % MOOD_COUNT : (selected + d + MOOD_COUNT) % MOOD_COUNT;
        else
            page_no = s->layout == 2 ? (page_no + 24 + d) % 24 : (page_no + 4 + d) % 4;
        break;
    }
    case BRIGHT_DOWN:
        if (s->level > 5)
            s->level -= 5;
        set_light();
        break;
    case BRIGHT_UP:
        if (s->level < 100)
            s->level += 5;
        set_light();
        break;
    case SLEEP_LEN:
        s->timeout = (s->timeout + 1) % 5;
        break;
    case STYLE:
        s->style = (s->style + 1) % 6;
        break;
    case COLOR:
        s->color = (s->color + 1) % 10;
        break;
    case FX:
        s->fx = !s->fx;
        react(&app.pet, MOOD_STARRY, 3300, now);
        break;
    case MODE:
        s->mode = (s->mode + 1) % 3;
        break;
    case ECO:
        s->autoeco = !s->autoeco;
        break;
    case AUDIO:
        s->sound = !s->sound;
        chirp(770);
        break;
    case QUIET:
        s->quiet = !s->quiet;
        break;
    case RADIO:
        if (find_phone) {
            gb_find_phone(false);
            find_phone = false;
        }
        s->radio = (s->radio + 1) % 3;
        break;
    case REST:
        if (app.usb) {
            go(HOME);
            app.charge_rest = true;
            screen(false);
        }
        return;
    case PHONE:
        if (gb_on()) {
            find_phone = !find_phone;
            gb_find_phone(find_phone);
            stop_find = now + 30000;
        }
        break;
    case PLAY:
    case SKIP:
    case REWIND:
    case UP:
    case DOWN:
        if (s->radio == 2)
            ble_media((int[]){0xcd, 0xb5, 0xb6, 0xe9, 0xea}[id - PLAY]);
        else
            gb_command(PHONE_PLAY_PAUSE + id - PLAY, 0);
        return;
    case ANSWER:
    case REJECT:
        gb_command(id == ANSWER ? PHONE_CALL_ANSWER : PHONE_CALL_DECLINE, 0);
        break;
    case SYNC_PLAN:
        if (app.linked) {
            gb_sync_calendar();
            chirp(770);
        }
        return;
    case OPEN_PHONE:
        if (cursor < count && inbox[cursor].id == uid)
            gb_command(PHONE_NOTE_OPEN, uid);
        return;
    case DISMISS:
        if (cursor >= count || inbox[cursor].id != uid)
            return;
        gb_command(PHONE_NOTE_DISMISS, uid);
        phone_note_gone(uid);
        go(MESSAGES);
        return;
    case SHUTTER:
        shutter_at = 0;
        ble_media(0xe9);
        return;
    case CLICK:
    case RIGHTCLICK:
        pointer(0, 0, 0, id == CLICK ? 1 : 2);
        pointer(0, 0, 0, 0);
        return;
    case SCROLLUP:
    case SCROLLDOWN:
        pointer(0, 0, id == SCROLLUP ? 2 : -2, 0);
        return;
    case PLUS:
    case MINUS: {
        int d = id == PLUS ? 1 : -1;
        if (app.page == GOAL)
            goal = LV_CLAMP(500, goal + 500 * d, 30000);
        else if (!timer_end) {
            minutes = LV_CLAMP(1, minutes + d, 90);
            paused_timer = 0;
        }
        break;
    }
    case START:
        if (app.page == WATCH) {
            if (stopwatch)
                watch_ms += now - start_ms;
            else
                start_ms = now;
            stopwatch = !stopwatch;
        } else if (app.page == FOCUS) {
            if (focus_end) {
                paused_focus = remain(focus_end);
                focus_end = 0;
            } else
                focus_end = now + 1000 * (paused_focus ? paused_focus : work_session ? 1500 : 300);
        } else {
            if (timer_end) {
                paused_timer = remain(timer_end);
                timer_end = 0;
            } else
                timer_end = now + 1000 * (paused_timer ? paused_timer : minutes * 60);
        }
        break;
    case RESET:
        if (app.page == WATCH) {
            stopwatch = false;
            watch_ms = last_lap = 0;
            memset(laps, 0, sizeof laps);
        }
        if (app.page == TIMER)
            timer_end = paused_timer = 0;
        if (app.page == FOCUS) {
            focus_end = paused_focus = 0;
            work_session = true;
            rounds = 0;
        }
        if (app.page == XO) {
            restart_xo();
        }
        break;
    case ROLL:
        if (app.page == REACTION) {
            if (game_wait) {
                score = due(now, game_at) ? (int)(now - game_at) : -1;
                if (score > 0 && (!best || score < best))
                    best = score;
                game_wait = false;
            } else {
                game_wait = true;
                game_at = now + 1300 + esp_random() % 2800;
            }
        } else {
            roll = 1 + esp_random() % (app.page == ORACLE ? 12 : 6);
            random_at = now + 560;
            toss = true;
            care(2, 2);
        }
        chirp(550 + roll * 40);
        break;
    case DRINK:
    case FEED:
        care(id == FEED ? 0 : 1, id == FEED ? 25 : 10);
        care(3, 4);
        life_save();
        go(HOME);
        react(&app.pet, id == FEED ? MOOD_GIGGLE : MOOD_BUBBLES, 3450, now);
        chirp(780);
        return;
    case SNOOZE:
        go(HOME);
        screen(false);
        return;
    }
    s->goal = goal;
    if ((id >= BRIGHT_DOWN && id <= RADIO) || (id >= SKIN && id <= DEBUG) || app.page == GOAL)
        persist();
    rebuild = true;
}
void key_press(int key)
{
    if (app.dark) {
        ui_wake();
        return;
    }
    app.last_input = now_ms();
    if (app.page == ALERT) {
        go(HOME);
        return;
    }
    if (app.page == WATCH || app.page == FOCUS || app.page == TIMER) {
        action(key ? (app.page == WATCH && stopwatch ? LAP : START) : RESET);
        return;
    }
    if (app.page == REMOTE) {
        slide(key != 0);
        return;
    }
    if (app.page == CAMERA) {
        action(SHUTTER);
        return;
    }
    if (app.page == COIN || app.page == DICE || app.page == ORACLE || app.page == REACTION) {
        action(ROLL);
        return;
    }
    if (app.page == LABYRINTH) {
        action(RETRY);
        return;
    }
    if (app.page != HOME) {
        go(HOME);
        return;
    }
    if (key)
        screen(false);
    else {
        care(3, 5);
        react(&app.pet, esp_random() & 1 ? MOOD_SHY : MOOD_CHEEKY, 2600, now_ms());
        chirp(790);
    }
}
void motion_event(int event)
{
    if (app.prefs.no_shake || event != 1)
        return;
    if (app.page == COIN || app.page == DICE || app.page == ORACLE)
        action(ROLL);
    else if (app.page == HOME)
        chirp(410);
}
void on_touch(bool down, int x, int y)
{
    uint32_t now = now_ms();
    if (down)
        app.last_input = now;
    if (down && !held) {
        held = true;
        ox = tx = x;
        oy = ty = y;
        moved = 0;
        press = now;
    } else if (down) {
        if (app.page == REMOTE && y > 110 && y < 230) {
            int dx = LV_CLAMP(-100, x - tx, 100), dy = LV_CLAMP(-100, y - ty, 100);
            if (dx || dy)
                pointer(dx, dy, 0, drag);
        }
        moved += abs(x - tx) + abs(y - ty);
        tx = x;
        ty = y;
    } else if (held) {
        held = false;
        int dx = tx - ox, dy = ty - oy;
        if (app.page == HOME) {
            if (abs(dx) > 86 && abs(dx) > abs(dy) && now - press < 550 && moved < abs(dx) * 2 + 50)
                go(dx < 0 ? MOBILE : MENU);
            else if (abs(dy) > 105 && abs(dy) > abs(dx) && now - press < 520)
                go(dy < 0 ? CLOCK : SETTINGS);
            else if (now - press > 800 && moved < 25)
                go(LOOK);
            else {
                bool stroke = moved > 38 || now - press > 330;
                pet_touch(&app.pet, stroke, now);
                care(3, stroke ? 8 : 1);
                if (stroke && esp_random() % 3 == 0)
                    react(&app.pet, MOOD_CRUSH, 3400, now);
                chirp(stroke ? 780 : 540);
            }
        } else if (((app.page == MENU && app.prefs.layout != 1) || app.page == MOODS) && abs(dx) > 88 &&
                   abs(dy) < 80)
            action(dx > 0 ? PREV : NEXT);
        else if (app.page == LAMP && oy > 80) {
            if (abs(dy) > 35) {
                app.prefs.level = LV_CLAMP(5, app.prefs.level - 5 * (dy / 15), 100);
                set_light();
                persist();
            } else if (moved < 25) {
                held_color = (held_color + 1) % 5;
                rebuild = true;
            }
        }
    }
}
static bool can_interrupt(void)
{
    return !app.prefs.quiet && !app.charge_rest && !app.face_down && !alarm;
}
static void schedule_changed(void)
{
    if (app.page == ALARMS || app.page == CALENDAR)
        rebuild = true;
}
static void clear_inbox(void)
{
    count = cursor = 0;
    answer = -1;
    uid = reply_to = 0;
    memset(inbox, 0, sizeof inbox);
}
void phone_link(int state, int unused)
{
    bool lost = app.linked && state == PHONE_OFF;
    app.linked = state == PHONE_ON;
    if (!app.linked) {
        find_phone = false;
        clear_inbox();
        *track = *caller = 0;
        shutter_at = 0;
        if (app.page == DETAILS || app.page == REPLIES || target == DETAILS || target == REPLIES)
            go(MOBILE);
        if (lost && app.prefs.radio == 1 && !app.prefs.no_loss && can_interrupt()) {
            ui_wake();
            react(&app.pet, MOOD_LONELY, 3600, now_ms());
            chirp(380);
        }
    }
    if (app.page == MOBILE || app.page == MESSAGES || app.page == CALENDAR || app.page == ALARMS)
        rebuild = true;
}
void phone_note_gone(uint32_t id)
{
    for (int i = 0; i < count; i++)
        if (inbox[i].id == id) {
            if (cursor == i &&
                (app.page == DETAILS || app.page == REPLIES || target == DETAILS || target == REPLIES)) {
                reply_to = 0;
                answer = -1;
                go(MESSAGES);
            } else if (cursor > i)
                cursor--;
            count--;
            memmove(inbox + i, inbox + i + 1, (count - i) * sizeof *inbox);
            memset(inbox + count, 0, sizeof *inbox);
            if (app.page == MESSAGES || app.page == MOBILE)
                rebuild = true;
            return;
        }
}
void phone_note(uint32_t id, const char *src, const char *title, const char *body, int h, int m, bool reply)
{
    if (app.prefs.no_notify)
        return;
    phone_note_gone(id);
    if (count == 12)
        phone_note_gone(inbox[11].id);
    if (cursor < count)
        cursor++;
    memmove(inbox + 1, inbox, count * sizeof *inbox);
    count++;
    msg_t *msg = inbox;
    *msg = (msg_t){.id = id, .reply = reply};
    snprintf(msg->from, sizeof msg->from, "%02d:%02d   %s", h, m, src);
    snprintf(msg->title, sizeof msg->title, "%s", title);
    snprintf(msg->body, sizeof msg->body, "%s", body);
    if (app.page == MESSAGES || app.page == MOBILE)
        rebuild = true;
    if (can_interrupt()) {
        ui_wake();
        react(&app.pet, MOOD_POP, 2800, now_ms());
        chirp(960);
    }
}
void phone_track(const char *song, const char *artist, int length, float pos, bool active)
{
    snprintf(track, sizeof track, "%.76s\n%.76s", song ? song : "", artist ? artist : "");
    playing = active;
    total = LV_CLAMP(0, length, 86400);
    elapsed = LV_CLAMP(0, (int)pos, 86400);
    track_at = now_ms();
}
void phone_call(uint32_t id, const char *name, const char *hint)
{
    snprintf(caller, sizeof caller, "%s", id ? (name ? name : "Звонок") : "");
    if (id && can_interrupt()) {
        ui_wake();
        go(MESSAGES);
        chirp(930);
    }
    if (app.page == MESSAGES)
        rebuild = true;
}
void trigger_alert(const char *s)
{
    snprintf(reason, sizeof reason, "%s", s);
    alarm = true;
    alert_end = now_ms() + 60000;
    noise_at = 0;
    ui_wake();
    go(ALERT);
}
static void find_me(bool active)
{
    if (active)
        trigger_alert("Я здесь!");
    else if (alarm && !strcmp(reason, "Я здесь!")) {
        alarm = false;
        if (app.page == ALERT)
            go(HOME);
    }
}
static void forecast(void)
{
    const gb_weather_t *w = gb_weather();
    react(&app.pet,
          w->code / 100 == 6   ? MOOD_FREEZE
          : w->code / 100 == 5 ? MOOD_RAIN
          : w->temp_c >= 30    ? MOOD_HEAT
          : w->temp_c < 0      ? MOOD_FREEZE
                               : MOOD_STARRY,
          3300, now_ms());
}
static void schedule(uint32_t now)
{
    static int64_t minute;
    if (focus_end && due(now, focus_end)) {
        paused_focus = 0;
        if (work_session)
            rounds++;
        work_session = !work_session;
        focus_end = now + (work_session ? 1500000 : 300000);
        trigger_alert(work_session ? "Время работать" : "Перерыв на 5 минут");
    }
    if (timer_end && due(now, timer_end)) {
        timer_end = paused_timer = 0;
        trigger_alert("Время вышло");
    }
    if (minute != time(NULL) / 60) {
        minute = time(NULL) / 60;
        struct tm tm;
        time_local(&tm);
        const gb_alarm_t *a;
        int n = gb_alarms(&a);
        for (int i = 0; i < n; i++)
            if (a[i].on && a[i].h == tm.tm_hour && a[i].m == tm.tm_min &&
                (!a[i].rep || (a[i].rep & (1 << ((tm.tm_wday + 6) % 7))))) {
                gb_alarm_fired(i);
                trigger_alert("Будильник");
            }
    }
    if (alarm && due(now, alert_end)) {
        alarm = false;
        gb_found();
        if (app.page == ALERT)
            go(HOME);
    }
    if (alarm && app.page != ALERT && !rebuild) {
        ui_wake();
        go(ALERT);
    }
    if (alarm && due(now, noise_at)) {
        chirp(990);
        noise_at = now + 1100;
    }
}

static void update(uint32_t now)
{
    char a[160] = "", b[160] = "";
    struct tm tm;
    time_local(&tm);
    page_t p = app.page;
    switch (p) {
    case CLOCK:
        if (app.prefs.theme == 2) {
            move_hands(&tm);
            return;
        }
        if (tm.tm_year < 120)
            strcpy(a, "--:--");
        else if (app.prefs.theme == 1)
            snprintf(a, sizeof a, "%02d:%02d", tm.tm_hour, tm.tm_min);
        else if (app.prefs.theme == 3)
            snprintf(a, sizeof a, "%02d %02d %02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
        else
            snprintf(a, sizeof a, "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
        if (gb_weather()->have)
            snprintf(b, sizeof b, "%d°C   /   %d шагов   /   %d%%", gb_weather()->temp_c, app.pet.steps,
                     app.pct);
        else
            snprintf(b, sizeof b, "%02d.%02d   /   %d шагов   /   %d%%", tm.tm_mday, tm.tm_mon + 1,
                     app.pet.steps, app.pct);
        break;
    case WEATHER: {
        const gb_weather_t *w = gb_weather();
        if (w->have) {
            snprintf(a, sizeof a, "%s\n%d°C   %s", w->loc, w->temp_c, w->txt);
            snprintf(b, sizeof b, "От %d до %d°C\nВлажность %d%%", w->lo_c, w->hi_c, w->hum);
            if (w->uv >= 0)
                snprintf(b + strlen(b), sizeof b - strlen(b), "   УФ %d", w->uv);
            if (w->wind >= 0)
                snprintf(b + strlen(b), sizeof b - strlen(b), "\nВетер %d м/с", w->wind);
        } else
            strcpy(a, "Нет данных\nПодключи Gadgetbridge");
        break;
    }
    case POWER:
        if (app.pct < 0)
            strcpy(a, "--");
        else
            snprintf(a, sizeof a, "%d%%", app.pct);
        if (app.minutes > 0 && !app.usb)
            snprintf(b, sizeof b, "%d мВ   /   осталось ~%d ч %d мин", app.mv, app.minutes / 60,
                     app.minutes % 60);
        else
            snprintf(b, sizeof b, "%d мВ   /   %s\n%s", app.mv,
                     app.charging ? "Заряжается"
                     : app.usb    ? "Питание USB"
                                  : "Считаю расход",
                     eco(app.prefs, app.pct) ? "Экономия активна"
                     : app.usb               ? "В покое экран и связь выкл"
                                             : "От батареи");
        break;
    case STEP:
    case GOAL:
        snprintf(a, sizeof a, "%d", p == STEP ? app.pet.steps : goal);
        snprintf(b, sizeof b, "Цель  %d  /  %d%%", goal, (int)((int64_t)app.pet.steps * 100 / goal));
        lv_obj_set_width(bar, LV_CLAMP(1, app.pet.steps * 304 / goal, 304));
        break;
    case FOCUS:
    case TIMER:
    case WATCH: {
        unsigned n = p == WATCH     ? (watch_ms + (stopwatch ? now - start_ms : 0)) / 1000
                     : p == TIMER   ? (timer_end      ? remain(timer_end)
                                       : paused_timer ? paused_timer
                                                      : minutes * 60)
                     : focus_end    ? remain(focus_end)
                     : paused_focus ? paused_focus
                     : work_session ? 1500
                                    : 300;
        snprintf(a, sizeof a, "%02u:%02u", n / 60, n % 60);
        if (p == WATCH && laps[0])
            snprintf(b, sizeof b, "Круг  %u.%02u с", (unsigned)(laps[0] / 1000),
                     (unsigned)(laps[0] / 10 % 100));
        if (p == FOCUS)
            snprintf(b, sizeof b, "%s  /  раунд %d", work_session ? "Работа" : "Отдых", rounds + 1);
        break;
    }
    case INFO:
        snprintf(a, sizeof a, "Puglik 2.1.0\n%d кадр/с   /   %lu пропущено\n%lu с после запуска", app.fps,
                 (unsigned long)app.skipped, (unsigned long)(now / 1000));
        snprintf(b, sizeof b, "Яркость %d%%   /   IMU %s\n%s", light_level(app.prefs),
                 app.imu_ok ? "OK" : "—", app.connected ? "Bluetooth подключён" : "Нет связи Bluetooth");
        break;
    case SOUND:
        snprintf(a, sizeof a, "%d%%", app.peak * 100 / 32768);
        snprintf(b, sizeof b, "Примерно %d дБ", app.db);
        lv_obj_set_width(bar, 1 + app.peak * 299 / 32768);
        break;
    case ANDROID: {
        strcpy(a, app.linked             ? "Android подключён"
                  : app.connected        ? "Подключено"
                  : app.prefs.radio == 1 ? "Bangle.js Puglik"
                  : app.prefs.radio == 2 ? "Puglik Remote"
                                         : "Bluetooth выключен");
        if (app.last_sync)
            snprintf(b, sizeof b, "Часы обновлены %u мин назад", (unsigned)((now - app.last_sync) / 60000));
        else
            strcpy(b, "Время ещё не получено");
        break;
    }
    case MUSIC: {
        if (*track && *track != '\n') {
            int t = LV_MIN(total, elapsed + (playing ? (int)((now - track_at) / 1000) : 0));
            if (total > 0)
                snprintf(a, sizeof a, "%.112s\n%02d:%02d / %02d:%02d", track, t / 60, t % 60, total / 60,
                         total % 60);
            else
                snprintf(a, sizeof a, "%.150s", track);
        } else
            strcpy(a, app.prefs.radio == 2 ? "Пульт" : app.linked ? "Нет трека" : "Подключи телефон");
        break;
    }
    case ROUTE: {
        const route_t *r = gb_route();
        if (!r->active) {
            strcpy(b, "Нет маршрута");
            strcpy(a, app.linked ? "Запусти навигацию на телефоне" : "Подключи Gadgetbridge");
        } else {
            set(value, r->text);
            if (*r->distance)
                snprintf(b, sizeof b, "%s    %s", r->distance, r->eta);
            else if (r->meters >= 0)
                snprintf(b, sizeof b, "%d м    %s", r->meters, r->eta);
            else
                snprintf(b, sizeof b, "%s", r->eta);
            set(detail, b);
            return;
        }
        break;
    }
    case CAMERA:
        if (!app.connected || app.prefs.radio != 2) {
            shutter_at = 0;
            strcpy(a, "Подключи пульт");
        } else if (shutter_at) {
            if (due(now, shutter_at)) {
                shutter_at = 0;
                ble_media(0xe9);
            } else
                snprintf(a, sizeof a, "%u с", remain(shutter_at));
        } else
            strcpy(a, "Готово к съёмке");
        break;
    case LABYRINTH:
        maze_step();
        return;
    case HEARTS:
        hearts_step(now);
        return;
    case ORACLE:
    case COIN:
    case DICE: {
        if (toss && due(now, random_at))
            toss = false;
        int n = toss ? 1 + (int)((now / 70) % 6) : roll;
        if (p == ORACLE)
            strcpy(a, toss ? "..." : answers[(n - 1) % 12]);
        else if (p == COIN)
            strcpy(a, n % 2 ? "Орёл" : "Решка");
        else
            snprintf(a, sizeof a, "%d", 1 + (n - 1) % 6);
        break;
    }
    case REACTION:
        if (game_wait)
            strcpy(b, due(now, game_at) ? "Сейчас!" : "Жди сигнала");
        else if (score > 0) {
            snprintf(a, sizeof a, "%d", score);
            snprintf(b, sizeof b, "мс    /    рекорд %u", (unsigned)best);
        } else
            strcpy(b, score < 0 ? "Фальстарт" : "Жми, чтобы начать");
        break;
    case BREATH: {
        float t = (now % 10000) * .001f;
        float phase = t < 4 ? t * .25f : (10 - t) / 6;
        int r = 33 + 36 * (1 - cosf(3.141593f * phase));
        lv_obj_set_size(ball, 2 * r, 2 * r);
        lv_obj_set_pos(ball, 233 - r, 225 - r);
        strcpy(a, t < 4 ? "Вдох" : "Выдох");
        break;
    }
    case MAZE:
        bx += app.pet.ax * 7;
        by += app.pet.ay * 7;
        bx = LV_CLAMP(86, bx, 380);
        by = LV_CLAMP(139, by, 325);
        lv_obj_set_pos(ball, (int)bx - 9, (int)by - 9);
        if (fabsf(bx - 137) < 18 && fabsf(by - 172) < 18) {
            score++;
            chirp(990);
            bx = 233;
            by = 238;
        }
        snprintf(b, sizeof b, "Попадания  %d", score);
        break;
    default:
        return;
    }
    set(value, a);
    set(detail, b);
}
void ui_init(void)
{
    if (app.prefs.goal >= 500 && app.prefs.goal <= 50000)
        goal = app.prefs.goal;
    root = lv_screen_active();
    lv_obj_remove_style_all(root);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE);
    gb_on_find = find_me;
    gb_on_weather = forecast;
    gb_on_alarms = schedule_changed;
    react(&app.pet, PUG_EYE_WAKE, 1100, now_ms());
    go(HOME);
}
void ui_tick(uint32_t now)
{
    schedule(now);
    if (find_phone && due(now, stop_find)) {
        gb_find_phone(false);
        find_phone = false;
        if (app.page == MOBILE || app.page == ANDROID)
            rebuild = true;
    }
    static char last_turn[sizeof gb_route()->text];
    const route_t *route = gb_route();
    if (strcmp(last_turn, route->text)) {
        bool changed = !!*last_turn != route->active;
        strcpy(last_turn, route->text);
        if (changed && app.page == MOBILE && (app.prefs.no_nav || !route->active || !can_interrupt()))
            rebuild = true;
        if (route->active && !app.prefs.no_nav && can_interrupt() && !rebuild &&
            (app.page == HOME || app.page == ROUTE || app.page == MOBILE)) {
            ui_wake();
            if (app.page != ROUTE)
                go(ROUTE);
            chirp(870);
        }
    }
    if (app.dark)
        return;
    if (rebuild)
        render();
    if (alarm || app.page == LAMP || shutter_at)
        app.last_input = now;
    unsigned sleep = screen_timeout(app.prefs, app.pct);
    if (sleep && due(now, app.last_input + 1000 * sleep) && !held) {
        go(HOME);
        screen(false);
        return;
    }
    if (app.page == HOME || app.page == LOOK || app.page == MOODS) {
        if (app.page != MOODS)
            pet_tick(&app.pet, now);
        if (app.page == HOME) {
            log_mood();
            if (detail && due(now, refresh_at)) {
                char line[86];
                snprintf(line, sizeof line, "%d кадр/с   %d%%   %d шагов", app.fps, app.pct, app.pet.steps);
                set(detail, line);
                refresh_at = now + 1000;
            }
        }
        eyes_draw(now, held ? (tx - 233) / 233.f : 0, held ? (ty - 233) / 233.f : 0, held);
    } else if (due(now, refresh_at)) {
        update(now);
        refresh_at = now + (app.page == HEARTS || app.page == LABYRINTH || app.page == MAZE ||
                                    app.page == BREATH || app.page == REACTION
                                ? 16
                            : toss && (app.page == ORACLE || app.page == DICE || app.page == COIN) ? 70
                            : app.page == SOUND                                                    ? 120
                                                                                                   : 300);
    }
}
