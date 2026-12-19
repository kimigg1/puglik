// Real LVGL objects and UI dispatch with a memory-only display and simulated hardware.
#include <assert.h>
#include "ui.c"

state_t app = {.pct = 55, .prefs = {.level = 60, .timeout = 2, .sound = 1, .fx = 1}};
int joy[5] = {50, 50, 50, 50, 50};
static uint32_t clock_ms = 1000;
static char sent[512];
static unsigned packets;
static uint16_t frame[466 * 466];
uint32_t now_ms(void)
{
    return clock_ms;
}
void audio_notify(void) {}
void set_light(void) {}
void screen(bool on)
{
    app.dark = !on;
}
void persist(void) {}
void chirp(int pitch) {}
void life_save(void) {}
void care(int i, int n)
{
    assert(i >= 0 && i < 5);
}
void pointer(int x, int y, int wheel, int press) {}
void slide(bool next) {}
void ble_media(int key) {}
void reset_links(void) {}
void eyes_init(lv_obj_t *screen) {}
void eyes_draw(uint32_t t, float x, float y, bool held) {}
void invalidate_eyes(void) {}
static bool capture(const char *s)
{
    snprintf(sent, sizeof sent, "%s", s);
    packets++;
    return true;
}
static void flush(lv_display_t *d, const lv_area_t *area, uint8_t *px)
{
    lv_display_flush_ready(d);
}
static void tick(unsigned dt)
{
    clock_ms += dt;
    lv_tick_inc(dt);
    ui_tick(clock_ms);
    lv_timer_handler();
    lv_refr_now(NULL);
}
static void show(page_t p)
{
    go(p);
    tick(50);
    assert(app.page == p);
    tick(320);
}
static void swipe(int dx, int dy)
{
    on_touch(true, 233, 233);
    tick(75);
    on_touch(true, 233 + dx, 233 + dy);
    tick(75);
    on_touch(false, 233 + dx, 233 + dy);
    tick(50);
}
static void snap(const char *name)
{
    if (getenv("PUGLIK_FRAMES")) {
        char path[128];
        snprintf(path, sizeof path, "out/%s.raw", name);
        FILE *f = fopen(path, "wb");
        assert(f);
        assert(fwrite(frame, 1, sizeof frame, f) == sizeof frame);
        fclose(f);
    }
}
static void feed(const char *s)
{
    gb_feed(s, (int)strlen(s));
    tick(50);
}
int main(void)
{
    lv_init();
    lv_display_t *disp = lv_display_create(466, 466);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(disp, frame, NULL, sizeof frame, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(disp, flush);
    gb_host_t host = {.send = capture};
    gb_start(&host);
    ui_init();
    tick(50);
    assert(app.page == HOME);
    swipe(-134, 0);
    assert(app.page == MOBILE);
    snap("mobile");
    show(HOME);
    swipe(0, 142);
    assert(app.page == SETTINGS && scroll);
    assert(lv_obj_get_scroll_bottom(scroll) > 500);
    snap("settings");
    lv_obj_scroll_to_y(scroll, 421, LV_ANIM_OFF);
    action(QUIET);
    tick(60);
    assert(app.prefs.quiet && lv_obj_get_scroll_y(scroll) == 421);
    action(QUIET);
    tick(60);
    show(HOME);
    swipe(134, 1);
    assert(app.page == MENU);
    show(HOME);
    swipe(0, -144);
    assert(app.page == CLOCK);
    for (int i = 1; i < LAST; i++) {
        if (i == REPLIES || i == DETAILS || i == ALERT)
            continue;
        show((page_t)i);
        if (i == CARE)
            snap("care");
        if (i == TIMER)
            snap("timer");
    }
    for (int n = 0; n < 4; n++) {
        app.prefs.theme = n;
        app.prefs.layout = n;
        show(CLOCK);
        show(MENU);
        for (int i = 0; i < 25; i++) {
            action(NEXT);
            tick(40);
        }
    }
    app.prefs.layout = app.prefs.theme = 0;
    show(MOBILE);
    app.prefs.radio = 1;
    gb_link(true);
    tick(100);
    snap("connected");
    feed("GB({t:'notify',id:19,src:'Messenger',title:'\\u041c\\u0430\\u0448\\u0430',body:'"
         "\\u0423\\u0432\\u0438\\u0434\\u0438\\u043c\\u0441\\u044f \\u0432 "
         "\\u0448\\u0435\\u0441\\u0442\\u044c?',reply:true})\n");
    show(MESSAGES);
    action(ROW);
    tick(50);
    assert(app.page == DETAILS && uid == 19);
    snap("details");
    action(REPLY);
    tick(50);
    assert(app.page == REPLIES);
    unsigned before = packets;
    action(PHRASE + 2);
    tick(50);
    assert(answer == 2 && packets == before);
    snap("confirm");
    feed("GB({t:'notify',id:20,src:'Mail',title:'Bob',body:'Test',reply:true})\n");
    assert(cursor == 1 && inbox[cursor].id == 19);
    action(CONFIRM);
    tick(50);
    assert(packets == before + 1 && strstr(sent, "\"id\":19") && strstr(sent, "REPLY"));
    action(ROW);
    tick(50);
    action(REPLY);
    tick(50);
    action(PHRASE);
    tick(50);
    feed("GB({t:'notify-',id:20})\n");
    assert(app.page == MESSAGES && answer == -1 && packets == before + 1);
    feed("GB({t:'notify',id:24,title:'Test',reply:true})\n");
    action(ROW);
    tick(50);
    action(REPLY);
    tick(50);
    action(PHRASE);
    tick(50);
    feed("GB({t:'notify',id:24,title:'Updated',reply:false})\n");
    assert(app.page == MESSAGES && packets == before + 1 && answer == -1);
    for (unsigned i = 30; i < 50; i++)
        phone_note(i, "Mail", "Name", "Test", 10, 0, true);
    tick(50);
    assert(count == 12 && inbox[0].id == 49 && inbox[11].id == 38);
    show(MOBILE);
    feed("GB({t:'nav',instr:'\\u041d\\u0430\\u043b\\u0435\\u0432\\u043e \\u043d\\u0430 "
         "\\u0443\\u043b\\u0438\\u0446\\u0443 \\u041c\\u0438\\u0440\\u0430',distance:250,eta:'19:48'})\n");
    assert(app.page == ROUTE);
    snap("route");
    show(CALENDAR);
    feed("GB({t:'calendar',id:20,timestamp:2000000000,title:'\\u0423\\u0436\\u0438\\u043d \\u0441 "
         "\\u0434\\u0440\\u0443\\u0437\\u044c\\u044f\\u043c\\u0438',location:'"
         "\\u0426\\u0435\\u043d\\u0442\\u0440'})\n");
    snap("plan");
    show(MESSAGES);
    action(ROW);
    tick(50);
    action(REPLY);
    tick(50);
    action(PHRASE);
    tick(50);
    gb_link(false);
    tick(50);
    assert(!count && app.page == MOBILE && answer == -1 && !gb_route()->active);
    show(HOME);
    trigger_alert("Timer");
    tick(50);
    assert(app.page == ALERT);
    key_press(1);
    tick(50);
    assert(app.page == HOME);
    tick(31000);
    assert(app.dark);
    puts("LVGL: gestures, scrolling, screens, clock themes, messages, reconnect and sleep OK");
    return 0;
}
