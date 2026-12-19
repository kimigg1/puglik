#include "gb.h"
#include "gbjs.h"
#include "phone.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define LINE_MAX_                                                                                            \
    4096 /* a long notification in \u escapes; malloc'd (>= 2 KB lands in PSRAM on the board)                \
          */

void (*gb_on_find)(bool on);
void (*gb_on_weather)(void);
void (*gb_on_alarms)(void);

static struct {
    gb_host_t host;
    bool up, finding, playing, has_track;
    char *line;
    int len;
    bool overflow;
    gbjs_t *js;
    char track[64], artist[64];
    int dur, pos;
    uint32_t call_uid, calls;
    int bat;
    bool chg;
    gb_weather_t weather;
    gb_alarm_t alarms[GB_ALARMS];
    int nalarms;
} g = {.bat = -1};

void gb_start(const gb_host_t *host)
{
    g.host = *host;
    if (!g.line)
        g.line = malloc(LINE_MAX_);
    if (!g.js)
        g.js = malloc(sizeof *g.js);
}

bool gb_on(void)
{
    return g.up;
}

static bool send(const char *s)
{
    return g.up && g.host.send && g.host.send(s);
}

static void send_battery(void)
{
    if (g.bat < 0)
        return;
    char s[64];
    snprintf(s, sizeof s, "{\"t\":\"status\",\"bat\":%d,\"chg\":%d}\n", g.bat, g.chg ? 1 : 0);
    send(s);
}

static plan_t plans[12];
static route_t route;
static uint32_t reply_ids[12];

static int plan_count;
static unsigned activity_interval = 600;
unsigned gb_activity_seconds(void)
{
    return activity_interval;
}
static uint32_t message_id(gbjs_t *j, int o)
{
    double id = gbjs_num(j, o, "id", 0);
    if (!(id >= INT32_MIN && id <= INT32_MAX) || (int32_t)id != id)
        return 0;
    return (uint32_t)(int32_t)id;
}
void gb_sync_calendar(void)
{
    if (!g.up)
        return;
    char line[240] = "{\"t\":\"force_calendar_sync\",\"ids\":[";
    size_t n = strlen(line);
    for (int i = 0; i < plan_count; i++)
        n += snprintf(line + n, sizeof line - n, "%s%ld", i ? "," : "", (long)(int32_t)plans[i].id);
    strcpy(line + n, "]}\n");
    send(line);
}
void gb_clear_private(void)
{
    plan_count = 0;

    memset(plans, 0, sizeof plans);
    memset(&route, 0, sizeof route);
    memset(reply_ids, 0, sizeof reply_ids);
    memset(&g.weather, 0, sizeof g.weather);
    memset(g.alarms, 0, sizeof g.alarms);
    g.nalarms = 0;
}
const plan_t *gb_event(int i)
{
    return i >= 0 && i < plan_count ? &plans[i] : NULL;
}
const route_t *gb_route(void)
{
    return &route;
}
bool gb_sensitive(const char *s)
{
    if (!s)
        return false;
    const char *tokens[] = {"bank",     "otp",    "passw",   "verification", "code", "2fa",
                            "security", "парол",  "код",     "банк",         "сбер", "секрет",
                            "тинькофф", "т-банк", "тинькоф", "альфа",        "втб",  "вход"};
    char buf[640];
    int run = 0;
    size_t i = 0;
    for (; s[i] && i < sizeof buf - 1; i++) {
        unsigned char c = s[i];
        if (c >= '0' && c <= '9') {
            if (++run >= 4)
                return true;
        } else
            run = 0;
        if (c >= 'A' && c <= 'Z')
            c += 32;
        if (i && (unsigned char)s[i - 1] == 0xd0 && c >= 0x90 && c <= 0xaf) {
            if (c >= 0xa0) {
                buf[i - 1] = 0xd1;
                c -= 32;
            } else
                c += 32;
        }
        buf[i] = (char)c;
    }
    buf[i] = 0;
    for (size_t j = 0; j < sizeof tokens / sizeof *tokens; j++)
        if (strstr(buf, tokens[j]))
            return true;
    return s[i] != 0;
}
static void revoke(uint32_t id)
{
    if (!id)
        return;
    for (int i = 0; i < 12; i++)
        if (reply_ids[i] == id) {
            memmove(reply_ids + i, reply_ids + i + 1, (11 - i) * sizeof *reply_ids);
            reply_ids[11] = 0;
            break;
        }
}
bool gb_quick_reply(uint32_t id, const char *msg)
{
    if (!g.up || !id || !msg || !*msg || strlen(msg) > 64)
        return false;
    bool ok = false;
    for (int i = 0; i < 12; i++)
        if (reply_ids[i] == id)
            ok = true;
    if (!ok)
        return false;
    char q[412], line[510];
    gbjs_quote(q, sizeof q, msg);
    snprintf(line, sizeof line, "{\"t\":\"notify\",\"id\":%ld,\"n\":\"REPLY\",\"msg\":%s}\n",
             (long)(int32_t)id, q);
    if (!send(line))
        return false;
    revoke(id);
    return true;
}
void gb_link(bool up)
{
    if (up == g.up)
        return;
    g.up = up, g.len = 0, g.overflow = false;
    phone_link(up ? PHONE_ON : PHONE_OFF, 0);
    if (!up) {
        activity_interval = 600;
        if (g.line)
            memset(g.line, 0, LINE_MAX_);
        gb_found();
        gb_clear_private();
        g.playing = g.has_track = false;
        g.track[0] = g.artist[0] = 0;
        g.dur = g.pos = 0;
        if (g.call_uid)
            phone_call(0, NULL, NULL), g.call_uid = 0;
        phone_track(NULL, NULL, 0, 0, false);
        return;
    }
    send("{\"t\":\"ver\",\"fw\":\"puglik\",\"hw\":\"Puglik\"}\n");
    send_battery();
}

static void local_hm(int *h, int *m)
{
    time_t t = time(NULL) + (g.host.tz_min ? g.host.tz_min() : 0) * 60;
    struct tm tm;
#ifdef _WIN32
    tm = *gmtime(&t);
#else
    gmtime_r(&t, &tm);
#endif
    *h = tm.tm_hour, *m = tm.tm_min;
}

static void show_track(void)
{
    phone_track(g.has_track ? g.track : NULL, g.artist, g.dur, (float)g.pos, g.playing);
}

static void copy(char *d, size_t n, const char *s)
{
    if (!s)
        s = "";
    size_t len = strlen(s);
    if (len >= n) {
        len = n - 1;
        while (len && (s[len] & 0xc0) == 0x80)
            len--;
    }
    memcpy(d, s, len);
    d[len] = 0;
}

/* one GB({...}) message */
static void message(int o)
{
    gbjs_t *j = g.js;
    const char *t = gbjs_str(j, o, "t", "");
    if (!strcmp(t, "notify")) {
        int h, m;
        local_hm(&h, &m);
        const char *src = gbjs_str(j, o, "src", ""), *title = gbjs_str(j, o, "title", NULL);
        const char *sender = gbjs_str(j, o, "sender", NULL), *subject = gbjs_str(j, o, "subject", NULL);
        const char *body = gbjs_str(j, o, "body", "");
        if (!title || !*title)
            title = sender && *sender ? sender : *src ? src : "Уведомление";
        char text[480];
        if (subject && *subject)
            snprintf(text, sizeof text, "%s\n%s", subject, body);
        else
            copy(text, sizeof text, body);
        uint32_t id = message_id(j, o);
        revoke(id);
        if (gb_sensitive(src) || gb_sensitive(title) || gb_sensitive(body) || gb_sensitive(subject) ||
            gb_sensitive(sender)) {
            phone_note_gone(id);
            return;
        }
        bool reply = id && gbjs_bool(j, o, "reply", false);
        memmove(reply_ids + 1, reply_ids, sizeof reply_ids - sizeof *reply_ids);
        reply_ids[0] = reply ? id : 0;
        phone_note(id, *src ? src : "Android", title, text, h, m, reply);
    } else if (!strcmp(t, "notify-")) {
        uint32_t id = message_id(j, o);
        revoke(id);
        phone_note_gone(id);
    } else if (!strcmp(t, "nav")) {
        const char *what = gbjs_str(j, o, "instr", "");
        memset(&route, 0, sizeof route);
        route.active = *what != 0;
        copy(route.text, sizeof route.text, what);
        copy(route.eta, sizeof route.eta, gbjs_str(j, o, "eta", ""));
        copy(route.turn, sizeof route.turn, gbjs_str(j, o, "action", ""));
        copy(route.distance, sizeof route.distance, gbjs_str(j, o, "distance", ""));
        route.meters = (int)gbjs_num(j, o, "distance", -1);
    } else if (!strcmp(t, "force_calendar_sync_start")) {
        gb_sync_calendar();
    } else if (!strcmp(t, "act")) {
        double interval = gbjs_num(j, o, "int", 60);
        // Keep radio use bounded even when the phone requests high-rate samples.
        activity_interval = gbjs_bool(j, o, "stp", false) && interval >= 1 && interval <= 600
                                ? (interval < 5 ? 5 : (unsigned)interval)
                                : 600;
    } else if (!strcmp(t, "calendar") || !strcmp(t, "calendar-")) {
        uint32_t id = message_id(j, o);
        for (int i = 0; i < plan_count; i++)
            if (plans[i].id == id) {
                plan_count--;
                memmove(plans + i, plans + i + 1, (plan_count - i) * sizeof *plans);
                memset(plans + plan_count, 0, sizeof *plans);
                break;
            }
        if (gb_on_alarms)
            gb_on_alarms();
        if (!strcmp(t, "calendar-"))
            return;
        const char *title = gbjs_str(j, o, "title", ""), *place = gbjs_str(j, o, "location", "");
        int64_t stamp = (int64_t)gbjs_num(j, o, "timestamp", 0);
        double duration = gbjs_num(j, o, "durationInSeconds", 0);
        if (!(duration >= 0 && duration <= 31622400))
            return;
        if (gbjs_bool(j, o, "allDay", false) && !duration)
            duration = 86400;
        time_t now = time(NULL);
        if (stamp > 4102444800LL || stamp + duration + 60 < now || gb_sensitive(title) || gb_sensitive(place))
            return;
        while (plan_count && plans[0].start + plans[0].duration + 60 < now) {
            plan_count--;
            memmove(plans, plans + 1, plan_count * sizeof *plans);
        }
        int idx = 0;
        while (idx < plan_count && plans[idx].start <= stamp)
            idx++;
        if (idx >= 12)
            return;
        if (plan_count < 12)
            plan_count++;
        memmove(plans + idx + 1, plans + idx, (plan_count - idx - 1) * sizeof *plans);
        plans[idx] = (plan_t){.id = id, .start = stamp, .duration = (int)duration};
        copy(plans[idx].label, sizeof plans[idx].label, title);
        copy(plans[idx].place, sizeof plans[idx].place, place);
    } else if (!strcmp(t, "call")) {
        const char *cmd = gbjs_str(j, o, "cmd", "");
        if (!strcmp(cmd, "incoming")) {
            const char *name = gbjs_str(j, o, "name", ""), *num = gbjs_str(j, o, "number", "");
            g.call_uid = 0xCA110000u | (++g.calls & 0xFFFF);
            phone_call(g.call_uid, *name ? name : *num ? num : "Звонок", "входящий");
        } else if (g.call_uid) { /* accepted, rejected, started or over: the ringing stops */
            phone_call(0, NULL, NULL);
            g.call_uid = 0;
        }
    } else if (!strcmp(t, "musicinfo")) {
        g.pos = 0;
        copy(g.track, sizeof g.track, gbjs_str(j, o, "track", ""));
        copy(g.artist, sizeof g.artist, gbjs_str(j, o, "artist", ""));
        g.dur = (int)gbjs_num(j, o, "dur", 0), g.has_track = g.track[0] != 0;
        show_track();
    } else if (!strcmp(t, "musicstate")) {
        g.playing = !strcmp(gbjs_str(j, o, "state", ""), "play");
        g.pos = (int)gbjs_num(j, o, "position", 0);
        show_track();
    } else if (!strcmp(t, "find")) {
        g.finding = gbjs_bool(j, o, "n", false);
        if (gb_on_find)
            gb_on_find(g.finding);
    } else if (!strcmp(t, "weather")) {
        gb_weather_t *w = &g.weather;
        /* Gadgetbridge's temperatures are kelvin */
        w->temp_c = (int)(gbjs_num(j, o, "temp", 273) - 273),
        w->hi_c = (int)(gbjs_num(j, o, "hi", 273) - 273);
        w->lo_c = (int)(gbjs_num(j, o, "lo", 273) - 273), w->hum = (int)gbjs_num(j, o, "hum", -1);
        w->wind = (int)gbjs_num(j, o, "wind", -1);
        w->uv = (int)gbjs_num(j, o, "uv", -1);
        w->rain = (int)gbjs_num(j, o, "rain", -1), w->code = (int)gbjs_num(j, o, "code", 0);
        copy(w->txt, sizeof w->txt, gbjs_str(j, o, "txt", ""));
        copy(w->loc, sizeof w->loc, gbjs_str(j, o, "loc", ""));
        w->at = (int64_t)time(NULL), w->have = true;
        if (gb_on_weather)
            gb_on_weather();
    } else if (!strcmp(t, "alarm")) {
        int d = gbjs_get(j, o, "d");
        if (d < 0 || j->n[d].type != GBJS_ARR)
            return;
        gb_alarm_t alarms[GB_ALARMS];
        int count = 0;
        for (int c = j->n[d].child; c >= 0 && count < GB_ALARMS; c = j->n[c].next) {
            double h = gbjs_num(j, c, "h", -1), m = gbjs_num(j, c, "m", -1);
            double rep = gbjs_num(j, c, "rep", 0);
            /* Reject the whole update before overwriting a working schedule. */
            if (!(h >= 0 && h < 24 && m >= 0 && m < 60 && rep >= 0 && rep <= 127))
                return;
            if (h != (int)h || m != (int)m || rep != (int)rep)
                return;
            alarms[count++] = (gb_alarm_t){(uint8_t)h, (uint8_t)m, (uint8_t)rep, gbjs_bool(j, c, "on", true)};
        }
        memcpy(g.alarms, alarms, count * sizeof *alarms);
        g.nalarms = count;
        if (gb_on_alarms)
            gb_on_alarms();
    }
}

/* one line: GB({...}) messages, or the clock: setTime(1700000000);E.setTimeZone(3);... */
static void line(char *s, int n)
{
    while (n > 0 && (*s == 0x10 || *s == ' '))
        s++, n--; /* DLE: "don't echo" on a real Espruino */
    if (n >= 3 && !memcmp(s, "GB(", 3)) {
        int o = gbjs_parse(g.js, s + 3, (size_t)(n - 3));
        if (o >= 0)
            message(o);
        return;
    }
    s[n] = 0;
    char *st = strstr(s, "setTime("), *tz = strstr(s, "setTimeZone(");
    if (st && g.host.set_time) {
        long long unix_s = strtoll(st + 8, NULL, 10);
        int zone = tz ? (int)(strtod(tz + 12, NULL) * 60 + (strtod(tz + 12, NULL) < 0 ? -0.5 : 0.5))
                      : (g.host.tz_min ? g.host.tz_min() : 0);
        g.host.set_time(unix_s, zone);
    }
}

void gb_feed(const char *data, int n)
{
    if (!g.up || !g.line || !g.js)
        return;
    for (int i = 0; i < n; i++) {
        char c = data[i];
        if (c == '\n') {
            if (!g.overflow)
                line(g.line, g.len);
            memset(g.line, 0, g.len);
            memset(g.js, 0, sizeof *g.js);
            g.len = 0, g.overflow = false;
        } else if (g.len < LINE_MAX_ - 1)
            g.line[g.len++] = c;
        else
            g.overflow = true; /* too long to understand: drop the whole line */
    }
}

bool gb_command(int cmd, uint32_t uid)
{
    if (!g.up)
        return false;
    static const char *const music[] = {[PHONE_PLAY_PAUSE] = "",
                                        [PHONE_NEXT] = "next",
                                        [PHONE_PREV] = "previous",
                                        [PHONE_VOL_UP] = "volumeup",
                                        [PHONE_VOL_DOWN] = "volumedown"};
    char s[96];
    switch (cmd) {
    case PHONE_PLAY_PAUSE:
    case PHONE_NEXT:
    case PHONE_PREV:
    case PHONE_VOL_UP:
    case PHONE_VOL_DOWN:
        if (cmd == PHONE_PLAY_PAUSE)
            g.playing = !g.playing, show_track(); /* the phone confirms with musicstate */
        snprintf(s, sizeof s, "{\"t\":\"music\",\"n\":\"%s\"}\n",
                 cmd == PHONE_PLAY_PAUSE ? (g.playing ? "play" : "pause") : music[cmd]);
        break;
    case PHONE_CALL_ANSWER:
    case PHONE_CALL_DECLINE:
        snprintf(s, sizeof s, "{\"t\":\"call\",\"n\":\"%s\"}\n",
                 cmd == PHONE_CALL_ANSWER ? "ACCEPT" : "REJECT");
        if (!g.call_uid)
            return false;
        phone_call(0, NULL, NULL);
        g.call_uid = 0;
        break;
    case PHONE_NOTE_OPEN:
    case PHONE_NOTE_DISMISS:
        if (!uid)
            return false;
        if (cmd == PHONE_NOTE_DISMISS)
            revoke(uid);
        snprintf(s, sizeof s, "{\"t\":\"notify\",\"id\":%ld,\"n\":\"%s\"}\n", (long)(int32_t)uid,
                 cmd == PHONE_NOTE_OPEN ? "OPEN" : "DISMISS");
        break;
    default:
        return false; /* the camera's shutter and pairing are not Gadgetbridge's */
    }
    return send(s);
}

void gb_battery(int pct, bool charging)
{
    if (pct == g.bat && charging == g.chg)
        return;
    g.bat = pct, g.chg = charging;
    send_battery();
}

void gb_steps(int new_steps)
{
    if (new_steps <= 0)
        return;
    char s[64];
    snprintf(s, sizeof s, "{\"t\":\"act\",\"stp\":%d}\n", new_steps);
    send(s);
}

void gb_find_phone(bool ring)
{
    send(ring ? "{\"t\":\"findPhone\",\"n\":true}\n" : "{\"t\":\"findPhone\",\"n\":false}\n");
}

const gb_weather_t *gb_weather(void)
{
    return &g.weather;
}

int gb_alarms(const gb_alarm_t **out)
{
    *out = g.alarms;
    return g.nalarms;
}

void gb_alarm_fired(int i)
{
    if (i >= 0 && i < g.nalarms && !g.alarms[i].rep)
        g.alarms[i].on = false;
}

bool gb_finding(void)
{
    return g.finding;
}

void gb_found(void)
{
    if (!g.finding)
        return;
    g.finding = false;
    if (gb_on_find)
        gb_on_find(false);
}
