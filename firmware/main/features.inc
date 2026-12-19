// Panels share the same event dispatch as the main UI. All state belongs to the UI task.
enum {
    SKIN = 225,
    LAYOUT,
    WAKE,
    FLIP,
    SHAKE,
    PUFF,
    BANG,
    NOTIFS,
    LOSS,
    NAV_POP,
    CLOCK_MOOD,
    BAT_MOOD,
    DEBUG,
    LAP,
    TOGETHER,
    DRAG,
    SLIDE_LEFT,
    SLIDE_RIGHT,
    FORGET,
    TRAIN,
    REPLY,
    CONFIRM,
    CLEAR_LOCAL,
    RETRY,
    SHOOT_DELAY,
    OPEN_PHONE,
    SYNC_PLAN,
    PHRASE = 260,
    ROW = 300
};
typedef struct {
    uint32_t id;
    char from[58], title[96], body[462];
    bool reply;
} msg_t;
static msg_t inbox[12];
static int count, cursor, answer = -1;
static uint32_t reply_to, track_at, shutter_at, laps[5], last_lap;
static int total, elapsed, mode_pos, held_color;
static bool playing, drag, together, confirm_forget, reply_failed;
static lv_obj_t *scroll, *mark, *clockhands[3];
static lv_point_precise_t hands[3][2];
static const char *phrases[] = {"Да", "Нет", "Спасибо!", "Отвечу позже", "Уже в пути", "Перезвоню"};
static const char *skins[] = {"Зефир", "Океан", "Приборы", "Терминал"};
static const char *layouts[] = {"Страницы", "Список", "Карусель", "Соты"};
static const uint32_t bulbs[] = {0xffffff, 0xffcb74, 0xff344a, 0x92dfff, 0x93ffac};
static const char *answers[] = {"Определённо", "Спроси завтра",   "Шансы хорошие", "Вряд ли",
                                "Самое время", "Есть сомнения",   "Да!",           "Пока неясно",
                                "Не сегодня",  "Почти наверняка", "Нет",           "Дай себе паузу"};
static uint32_t random_at;
static page_t last_mode;
static bool toss;
static int marble_x, marble_y;
static int next_id = 0;
static void entry(const char *s, int id, bool active)
{
    lv_obj_t *o = box(scroll, 6, 6 + next_id * 61, 314, 54, 21, active ? PINK : PANEL);
    next_id++;
    if (id >= 0) {
        lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(o, lv_color_hex(0x935588), LV_STATE_PRESSED);
        lv_obj_add_event_cb(o, chosen, LV_EVENT_CLICKED, (void *)(intptr_t)id);
    }
    lv_obj_t *l = lv_label_create(o);
    lv_obj_set_style_text_font(l, &manrope, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(active ? 0x160f20 : FG), 0);
    lv_obj_set_width(l, 292);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_height(l, 30);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(l, s);
    lv_obj_center(l);
}
static void open_list(void)
{
    next_id = 0;
    scroll = box(root, 70, 121, 326, 267, 20, 0);
    lv_obj_add_flag(scroll, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_MOMENTUM);
    lv_obj_set_scroll_dir(scroll, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(scroll, LV_SCROLLBAR_MODE_ON);
    lv_obj_set_style_bg_color(scroll, lv_color_hex(PINK), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(scroll, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_width(scroll, 3, LV_PART_SCROLLBAR);
}
static void option(const char *s, int id, bool active)
{
    char label[120];
    snprintf(label, sizeof label, "%s   %s", s, active ? "вкл" : "выкл");
    entry(label, id, false);
}
static void finish_list(void)
{
    lv_obj_update_layout(scroll);
    if (last_mode == app.page)
        lv_obj_scroll_to_y(scroll, mode_pos, LV_ANIM_OFF);
}
static void settings(void)
{
    settings_t s = app.prefs;
    char title[110];
    open_list();
    entry("Глаза и эффекты", LOOK, true);
    entry("Стиль и меню", THEMES, false);
    snprintf(title, sizeof title, "Яркость  %d%%    +", light_level(s));
    entry(title, BRIGHT_UP, false);
    entry("Яркость    -", BRIGHT_DOWN, false);
    if (s.timeout)
        snprintf(title, sizeof title, "Сон через %u с", sleep_seconds[s.timeout]);
    else
        strcpy(title, "Сон выключен");
    entry(title, SLEEP_LEN, false);
    entry("Телефон и связь", MOBILE, true);
    entry(modes[s.mode], MODE, false);
    option("Экономия с 20%", ECO, s.autoeco);
    option("Голос питомца", AUDIO, s.sound);
    option("Не беспокоить", QUIET, s.quiet);
    option("Подъём", WAKE, !s.no_lift);
    option("Переворот", FLIP, !s.no_flip);
    option("Тряска", SHAKE, !s.no_shake);
    option("Дуновение", PUFF, s.breath);
    option("Хлопок", BANG, s.noise);
    option("Время суток", CLOCK_MOOD, !s.no_clock);
    option("Реакция на заряд", BAT_MOOD, !s.no_bat);
    option("Уведомления", NOTIFS, !s.no_notify);
    option("Потеря связи", LOSS, !s.no_loss);
    option("Подсказки пути", NAV_POP, !s.no_nav);
    option("Статистика", DEBUG, s.dev);
    entry("История эмоций", HISTORY, false);
    entry("Система", INFO, false);
    finish_list();
}
static void hub(void)
{
    open_list();
    entry(app.linked      ? "Android подключён"
          : app.connected ? (app.prefs.radio == 1 ? "Жду Gadgetbridge" : "Подключён пульт")
                          : "Настроить связь",
          ANDROID, true);
    char t[68];
    snprintf(t, sizeof t, "Сообщения    %d", count);
    entry(t, MESSAGES, false);
    entry("Музыка", MUSIC, false);
    entry(gb_route()->active ? "Маршрут активен" : "Маршрут", ROUTE, gb_route()->active);
    entry("Календарь", CALENDAR, false);
    entry("Будильники", ALARMS, false);
    entry("Погода", WEATHER, false);
    entry(find_phone ? "Прекратить поиск" : "Найти телефон", PHONE, false);
    entry("Камера", CAMERA, false);
    entry("Пульт и слайды", REMOTE, false);
    option("Не беспокоить", QUIET, app.prefs.quiet);
    option("Сообщения", NOTIFS, !app.prefs.no_notify);
    option("Потеря связи", LOSS, !app.prefs.no_loss);
    entry("Очистить данные", CLEAR_LOCAL, false);
    if (app.prefs.radio)
        entry(confirm_forget ? "Точно отвязать?" : "Забыть устройства", FORGET, false);
    finish_list();
}
static void inbox_screen(void)
{
    if (*caller) {
        text("Входящий звонок", 140, 339, MUTED, false);
        text(caller, 194, 327, FG, false);
        pair("Отклонить", "Ответить", 302, REJECT, ANSWER);
    } else if (!count) {
        text("Новых сообщений нет", 195, 344, FG, false);
        center("Телефон", 296, MOBILE, true);
    } else {
        open_list();
        for (int i = 0; i < count; i++)
            entry(inbox[i].from, ROW + i, i == 0);
        finish_list();
    }
}
static void read_message(void)
{
    if (cursor >= count) {
        go(MESSAGES);
        return;
    }
    msg_t *m = &inbox[cursor];
    uid = m->id;
    lv_obj_t *body = box(root, 60, 130, 346, 162, 20, PANEL);
    lv_obj_add_flag(body, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(body, LV_DIR_VER);
    lv_obj_t *label = lv_label_create(body);
    lv_obj_set_style_text_font(label, &manrope, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(FG), 0);
    lv_obj_set_width(label, 306);
    lv_obj_set_pos(label, 20, 8);
    lv_label_set_text_fmt(label, "%s\n%s\n%s", m->from, m->title, m->body);
    if (uid)
        pair("На телефон", "Убрать", 305, OPEN_PHONE, DISMISS);
    if (m->reply)
        center("Быстрый ответ", 363, REPLY, true);
}
static void replies(void)
{
    if (cursor >= count || inbox[cursor].id != reply_to || !inbox[cursor].reply) {
        go(MESSAGES);
        return;
    }
    if (answer < 0) {
        open_list();
        for (int i = 0; i < 6; i++)
            entry(phrases[i], PHRASE + i, false);
        entry("Отмена", MESSAGES, false);
        finish_list();
    } else {
        lv_obj_t *name = text(inbox[cursor].title, 166, 328, FG, false);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_set_height(name, 32);
        lv_obj_t *src = text(reply_failed ? "Нет связи" : inbox[cursor].from, 130, 320, MUTED, false);
        lv_label_set_long_mode(src, LV_LABEL_LONG_DOT);
        lv_obj_set_height(src, 32);
        text(phrases[answer], 225, 310, MINT, false);
        pair("Отмена", "Отправить", 300, MESSAGES, CONFIRM);
    }
}
static void phone_schedule(void)
{
    char line[180];
    open_list();
    if (app.page == ALARMS) {
        const gb_alarm_t *a;
        int n = gb_alarms(&a);
        for (int i = 0; i < n; i++) {
            snprintf(line, sizeof line, "%02d:%02d   %s   %s", a[i].h, a[i].m,
                     a[i].rep ? "повтор" : "один раз", a[i].on ? "вкл" : "выкл");
            entry(line, -1, a[i].on);
        }
        if (!n)
            entry("Нет будильников", -1, false);
    } else {
        if (app.linked)
            entry("Обновить", SYNC_PLAN, false);
        int before = next_id;
        for (int i = 0; i < 12; i++) {
            const plan_t *event = gb_event(i);
            if (!event)
                break;
            if (event->start + event->duration + 60 < time(NULL))
                continue;
            time_t stamp = event->start + app.zone * 60;
            struct tm t;
            gmtime_r(&stamp, &t);
            snprintf(line, sizeof line, "%02d.%02d   %02d:%02d", t.tm_mday, t.tm_mon + 1, t.tm_hour,
                     t.tm_min);
            entry(line, -1, true);
            entry(event->label, -1, false);
            if (*event->place)
                entry(event->place, -1, false);
        }
        if (next_id == before)
            entry("Нет событий", -1, false);
    }
    entry("К телефону", MOBILE, false);
    finish_list();
}
static void show_care(void)
{
    const char *labels[] = {"Еда", "Энергия", "Игры", "Внимание", "Прогулки"};
    for (int i = 0; i < 5; i++) {
        int y = 124 + i * 33;
        lv_obj_t *txt = text(labels[i], y, 144, MUTED, false);
        lv_obj_set_x(txt, 54);
        box(root, 209, y + 10, 163, 10, 5, PANEL);
        box(root, 209, y + 10, 1 + joy[i] * 162 / 100, 10, 5, joy[i] < 25 ? 0xff9556 : MINT);
    }
    pair("Поесть", "Попить", 297, FEED, DRINK);
    pair("Играть", "Спать", 353, TRAIN, SNOOZE);
}
static void timer_drag(lv_event_t *ev)
{
    if (timer_end)
        return;
    minutes = lv_arc_get_value(lv_event_get_target(ev));
    paused_timer = 0;
    refresh_at = 0;
}
static void show_dial(void)
{
    for (int i = 0; i < 12; i++) {
        float a = i * .523599f;
        box(root, 230 + 109 * sinf(a), 230 - 109 * cosf(a), 7, 7, 4, i % 3 ? MUTED : PINK);
    }
    for (int i = 0; i < 3; i++) {
        clockhands[i] = lv_line_create(root);
        lv_obj_set_style_line_width(clockhands[i], i == 0 ? 7 : i == 1 ? 4 : 2, 0);
        lv_obj_set_style_line_color(clockhands[i], lv_color_hex(i == 2 ? PINK : FG), 0);
        lv_obj_set_style_line_rounded(clockhands[i], true, 0);
    }
}
static void move_hands(const struct tm *tm)
{
    float angle[] = {tm->tm_hour * .523599f + tm->tm_min * .00872665f, tm->tm_min * .10472f,
                     tm->tm_sec * .10472f};
    for (int i = 0; i < 3; i++) {
        int len = i == 0 ? 55 : i == 1 ? 85 : 98;
        hands[i][0] = (lv_point_precise_t){233, 233};
        hands[i][1] = (lv_point_precise_t){233 + len * sinf(angle[i]), 233 - len * cosf(angle[i])};
        lv_line_set_points(clockhands[i], hands[i], 2);
    }
}
static int clips[10], history_size;
static void log_mood(void)
{
    if (history_size && clips[0] == app.pet.clip)
        return;
    if (history_size < 10)
        history_size++;
    memmove(clips + 1, clips, (history_size - 1) * sizeof(int));
    clips[0] = app.pet.clip;
}
static const char *common_names[] = {"Спокоен",
                                     "Радость",
                                     "Грусть",
                                     "Злится",
                                     "Удивление",
                                     "Сонливость",
                                     "Сон",
                                     "Скепсис",
                                     "Интерес",
                                     "Любовь",
                                     "Кружится голова",
                                     "Больно",
                                     "В тумане",
                                     "Подмигнул",
                                     "Укачало",
                                     "Приболел",
                                     "Устал",
                                     "Без сил",
                                     "Раздражён",
                                     "Ярость",
                                     "Гнев",
                                     "Ворчит",
                                     "Возмущён",
                                     "Спорит",
                                     "Обида",
                                     "Фу!",
                                     "Подозрение",
                                     "Ирония",
                                     "Испуг",
                                     "Нервничает",
                                     "Уныние",
                                     "Одиноко",
                                     "Хмурится",
                                     "Апатия",
                                     "Смущение",
                                     "Доволен собой",
                                     "Скука",
                                     "Шок",
                                     "Растерянность",
                                     "Задумался",
                                     "Восторг",
                                     "Озорство",
                                     "Доволен",
                                     "Уют",
                                     "Да",
                                     "Нет"};
static const char *mood_name(int n)
{
    if (n >= MOOD_COUNT)
        return (const char *[]){"Проснулся", "Моргнул", "Засыпает", "Осмотрелся"}[n - MOOD_COUNT];
    return n >= MOOD_KISS ? extra_names[n - MOOD_KISS] : common_names[n];
}
