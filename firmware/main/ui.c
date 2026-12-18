#include "app.h"
#include "phone.h"
#include "esp_random.h"
#include <time.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#define PINK 0xff70ba
#define FG 0xfff6fb
#define MUTED 0xb5b7d1
#define PANEL 0x221f34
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
static uint32_t press;
static char reason[84], track[128], note[520], caller[80];
static uint32_t uid;
static float bx, by;
static const char *styles[] = {"Классика", "Круглые", "Кошачьи", "Кубики", "Визор", "Луна"};
static const char *colors[] = {"Роза", "Лёд",    "Мята", "Янтарь", "Сирень",
                               "Снег", "Коралл", "Лайм", "Неон",   "Закат"};
static const char *modes[] = {"Обычный", "Экономия", "Максимум"};
static const char *radios[] = {"Выкл", "Android", "Пульт"};
static const char *titles[LAST] = {
    "Пуглик",    "Меню",    "Gemini", "Часы",    "Фокус",     "Таймер", "Шаги",    "Шумомер",
    "Настройки", "Батарея", "Связь",  "Музыка",  "Сообщения", "Погода", "Дыхание", "Секундомер",
    "Игры",      "Реакция", "Кубик",  "Монетка", "Фонарик",   "Эмоции", "Наклон",  "Крестики",
    "QR",        "Система", "Забота", "Цель",    "Сигнал",    "Глаза",  "Пульт",   "Визитка"};
static const page_t tiles[] = {CHAT,    CLOCK,    LOOK,  POWER,  SETTINGS, MOODS, STEP,  WEATHER,
                               ANDROID, MESSAGES, MUSIC, REMOTE, FOCUS,    TIMER, WATCH, BREATH,
                               CARE,    SOUND,    GAMES, LAMP,   CARD_QR,  BADGE, GOAL,  INFO};
static const char *extra_names[] = {"Поцелуй", "Подмигнул", "Хлопок",       "Искры",   "Смущение", "Дождик",
                                    "Пузыри",  "Вращение",  "Котик",        "Апчхи",   "Мороз",    "Жарко",
                                    "Песенка", "Хихиканье", "Прятки",       "Прыжки",  "Эврика",   "Икота",
                                    "Ниндзя",  "Конфетти",  "Чтение",       "Влюблён", "Орбита",   "Зевок",
                                    "Молния",  "Радуга",    "Проголодался", "Прищур",  "Бабочка",  "Сон"};
void pointer(int, int, int, int);
static void action(int);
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
static void render(void)
{
    if (app.page == CHAT)
        chat_close();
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
    if (p == CHAT) {
        chat_open(root);
        return;
    }
    if (p == HOME) {
        eyes_init(root);
        return;
    }
    if (p == LOOK || p == MOODS)
        eyes_init(root);
    if (p == MENU) {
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
        lv_obj_set_style_bg_color(root, lv_color_white(), 0);
    btn(p == LOOK ? "<  Глаза" : p == MOODS ? "<  Эмоции" : "<  Меню", 156, 24, 154, 48, MENU, false);
    if (p != MOODS && p != LOOK && p != LAMP)
        text(titles[p], 85, 305, PINK, false);
    switch (p) {
    case CLOCK:
        num();
        center("Будильники", 313, ANDROID, false);
        break;
    case POWER:
        value = text("", 123, 350, FG, true);
        detail = text("", 190, 372, MUTED, false);
        center(app.usb ? "Зарядка в покое" : "Питание", 293, app.usb ? REST : MODE, true);
        center(modes[s.mode], 349, MODE, false);
        break;
    case SETTINGS:
        snprintf(line, sizeof line, "Яркость  %d%%", light_level(s));
        text(line, 140, 225, FG, false);
        btn("-", 52, 130, 66, 50, BRIGHT_DOWN, false);
        btn("+", 348, 130, 66, 50, BRIGHT_UP, false);
        if (s.timeout)
            snprintf(line, sizeof line, "Сон через %u с", sleep_seconds[s.timeout]);
        else
            strcpy(line, "Сон выключен");
        center(line, 191, SLEEP_LEN, false);
        pair("Глаза", s.sound ? "Звук вкл" : "Звук выкл", 251, LOOK, AUDIO);
        pair(s.autoeco ? "Эко 20% вкл" : "Эко 20% выкл", s.quiet ? "Тихо" : "Обычно", 313, ECO, QUIET);
        btn("Связь", 157, 372, 152, 45, ANDROID, false);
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
        if (selected >= MOOD_KISS)
            text(extra_names[selected - MOOD_KISS], 397, 220, FG, false);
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
        value = text("", 135, 350, FG, false);
        lv_obj_set_height(value, 142);
        lv_label_set_long_mode(value, LV_LABEL_LONG_DOT);
        if (*caller)
            pair("Отклонить", "Ответить", 304, REJECT, ANSWER);
        else
            center("Убрать", 320, DISMISS, false);
        break;
    case MUSIC:
        value = text("", 135, 350, FG, false);
        lv_obj_set_height(value, 87);
        pair("Назад", "Дальше", 235, REWIND, SKIP);
        pair("Тише", "Громче", 294, DOWN, UP);
        center("Пуск / пауза", 354, PLAY, true);
        break;
    case REMOTE:
        text("Веди пальцем", 174, 340, MUTED, false);
        pair("Клик", "Правый", 238, CLICK, RIGHTCLICK);
        pair("Вверх", "Вниз", 298, SCROLLUP, SCROLLDOWN);
        center("Снимок", 356, SHUTTER, true);
        break;
    case FOCUS:
    case TIMER:
    case WATCH:
        num();
        if (p == TIMER)
            pair("- мин", "+ мин", 267, MINUS, PLUS);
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
        center("Покормить", 152, FEED, true);
        center("Напоить", 219, DRINK, false);
        center("Уложить спать", 286, SNOOZE, false);
        break;
    case GAMES:
        pair("Реакция", "Наклон", 143, REACTION, MAZE);
        pair("Крестики", "Кубик", 211, XO, DICE);
        center("Монетка", 285, COIN, false);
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
        for (int i = 0; i < 9; i++)
            btn(board[i] == 1   ? "X"
                : board[i] == 2 ? "O"
                                : " ",
                129 + i % 3 * 70, 130 + i / 3 * 70, 66, 66, CELL + i, board[i] == 1);
        center(grid_done ? "Сыграть ещё" : "Заново", 352, RESET, false);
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
    case CARD_QR: {
        lv_obj_t *q = lv_qrcode_create(root);
        lv_qrcode_set_size(q, 198);
        lv_obj_center(q);
        lv_obj_set_style_border_width(q, 12, 0);
        lv_obj_set_style_border_color(q, lv_color_white(), 0);
        const char *url = "https://github.com/kimigg1/puglik";
        lv_qrcode_update(q, url, strlen(url));
        text("Проект на GitHub", 363, 250, FG, false);
        break;
    }
    case BADGE:
        text("P U G L I K", 171, 300, FG, true);
        text("02   /   2026", 260, 270, MINT, false);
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
            board[id - CELL] = 1;
            if (!won()) {
                int i = esp_random() % 9;
                while (board[i])
                    i = (i + 1) % 9;
                board[i] = 2;
            }
            grid_done = won();
            rebuild = true;
        }
        return;
    }
    switch (id) {
    case PREV:
    case NEXT:
    case OTHER: {
        int d = id == PREV ? -1 : 1;
        if (app.page == MOODS)
            selected = id == OTHER ? esp_random() % MOOD_COUNT : (selected + d + MOOD_COUNT) % MOOD_COUNT;
        else
            page_no = (page_no + 4 + d) % 4;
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
    case DISMISS:
        gb_command(PHONE_NOTE_DISMISS, uid);
        *note = 0;
        break;
    case SHUTTER:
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
            watch_ms = 0;
        }
        if (app.page == TIMER)
            timer_end = paused_timer = 0;
        if (app.page == FOCUS) {
            focus_end = paused_focus = 0;
            work_session = true;
            rounds = 0;
        }
        if (app.page == XO) {
            memset(board, 0, sizeof board);
            grid_done = false;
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
        } else
            roll = 1 + esp_random() % 6;
        chirp(550 + roll * 40);
        break;
    case DRINK:
    case FEED:
        go(HOME);
        react(&app.pet, id == FEED ? MOOD_GIGGLE : MOOD_BUBBLES, 3450, now);
        chirp(780);
        return;
    case SNOOZE:
        go(HOME);
        screen(false);
        return;
    }
    if (id >= BRIGHT_DOWN && id <= RADIO)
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
    if (app.page == CHAT) {
        chat_button(key);
        return;
    }
    if (app.page != HOME) {
        go(HOME);
        return;
    }
    if (key == 1)
        screen(false);
    else
        go(MENU);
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
                pointer(dx, dy, 0, 0);
        }
        moved += abs(x - tx) + abs(y - ty);
        tx = x;
        ty = y;
    } else if (held) {
        held = false;
        int dx = tx - ox, dy = ty - oy;
        if (app.page == HOME) {
            if (abs(dx) > 86 && abs(dx) > abs(dy) && now - press < 550 && moved < abs(dx) * 2 + 50)
                go(dx < 0 ? CHAT : MENU);
            else if (abs(dy) > 105 && abs(dy) > abs(dx) && now - press < 520)
                go(dy < 0 ? CLOCK : SETTINGS);
            else if (now - press > 800 && moved < 25)
                go(LOOK);
            else {
                bool stroke = moved > 38 || now - press > 330;
                pet_touch(&app.pet, stroke, now);
                if (stroke && esp_random() % 3 == 0)
                    react(&app.pet, MOOD_CRUSH, 3400, now);
                chirp(stroke ? 780 : 540);
            }
        } else if ((app.page == MENU || app.page == MOODS) && abs(dx) > 88 && abs(dy) < 80)
            action(dx > 0 ? PREV : NEXT);
        else if (app.page == LAMP)
            go(HOME);
    }
}
void phone_link(int state, int unused)
{
    app.linked = state == PHONE_ON;
    if (!app.linked)
        find_phone = false;
}
void phone_note(uint32_t id, const char *src, const char *title, const char *body, int h, int m, bool silent)
{
    uid = id;
    snprintf(note, sizeof note, "%02d:%02d  %s\n%s\n%s", h, m, src, title, body);
    if (!app.prefs.quiet) {
        react(&app.pet, MOOD_POP, 2800, now_ms());
        chirp(960);
    }
}
void phone_note_gone(uint32_t id)
{
    if (id == uid)
        *note = 0;
}
void phone_track(const char *song, const char *artist, int length, float pos, bool playing)
{
    snprintf(track, sizeof track, "%s\n%s", song ? song : "", artist ? artist : "");
}
void phone_call(uint32_t id, const char *name, const char *hint)
{
    snprintf(caller, sizeof caller, "%s", name ? name : "");
    if (id && !app.prefs.quiet && !chat_pending()) {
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
    if (!chat_pending()) {
        ui_wake();
        go(ALERT);
    }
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
    if (alarm && !chat_pending() && app.page != ALERT && !rebuild) {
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
        if (tm.tm_year < 120)
            strcpy(a, "--:--");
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
        if (p == FOCUS)
            snprintf(b, sizeof b, "%s  /  раунд %d", work_session ? "Работа" : "Отдых", rounds + 1);
        break;
    }
    case INFO:
        snprintf(a, sizeof a, "Puglik 2.0.0\n%d кадр/с   /   %lu пропущено\n%lu с после запуска", app.fps,
                 (unsigned long)app.skipped, (unsigned long)(now / 1000));
        snprintf(b, sizeof b, "Яркость %d%%   /   IMU %s\n%s", light_level(app.prefs),
                 app.imu_ok ? "OK" : "—", app.connected ? "Bluetooth подключён" : "Нет связи Bluetooth");
        break;
    case SOUND:
        snprintf(a, sizeof a, "%d%%", app.peak * 100 / 32768);
        strcpy(b, "Пиковый уровень микрофона");
        lv_obj_set_width(bar, 1 + app.peak * 299 / 32768);
        break;
    case ANDROID: {
        strcpy(a, app.linked             ? "Android подключён"
                  : app.connected        ? "Подключено"
                  : app.prefs.radio == 1 ? "Bangle.js Puglik"
                  : app.prefs.radio == 2 ? "Puglik Remote"
                                         : "Bluetooth выключен");
        const gb_alarm_t *alarms;
        int n = gb_alarms(&alarms);
        snprintf(b, sizeof b, "Будильников  %d", n);
        if (n)
            snprintf(b, sizeof b, "Будильников  %d   /   %02d:%02d", n, alarms[0].h, alarms[0].m);
        break;
    }
    case MUSIC:
        set(value, *track && *track != '\n' ? track : "Нет трека");
        return;
    case MESSAGES:
        set(value, *caller ? caller : *note ? note : "Новых сообщений нет");
        return;
    case COIN:
        strcpy(a, roll % 2 ? "Орёл" : "Решка");
        break;
    case DICE:
        snprintf(a, sizeof a, "%d", roll);
        break;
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
    root = lv_screen_active();
    lv_obj_remove_style_all(root);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE);
    gb_on_find = find_me;
    gb_on_weather = forecast;
    react(&app.pet, PUG_EYE_WAKE, 1100, now_ms());
    go(HOME);
}
void ui_tick(uint32_t now)
{
    schedule(now);
    if (app.dark)
        return;
    if (rebuild)
        render();
    if (chat_pending() || audio_busy() || alarm || app.page == LAMP)
        app.last_input = now;
    unsigned sleep = screen_timeout(app.prefs, app.pct);
    if (sleep && due(now, app.last_input + 1000 * sleep) && !held) {
        if (app.page == CHAT)
            chat_close();
        go(HOME);
        screen(false);
        return;
    }
    if (app.page == HOME || app.page == LOOK || app.page == MOODS) {
        if (app.page != MOODS)
            pet_tick(&app.pet, now);
        eyes_draw(now, held ? (tx - 233) / 233.f : 0, held ? (ty - 233) / 233.f : 0, held);
    } else if (due(now, refresh_at)) {
        update(now);
        refresh_at = now + (app.page == MAZE || app.page == BREATH || app.page == REACTION ? 16
                            : app.page == SOUND                                            ? 120
                                                                                           : 300);
    }
}
