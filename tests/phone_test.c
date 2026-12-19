// Standalone Gadgetbridge transport tests. Nothing here opens a Bluetooth adapter.
#include <assert.h>
#include <stdio.h>
#include <time.h>
#include <string.h>
#include "phone.h"
#include "gb.h"

static char out[600];
static unsigned writes, received, removed;
static uint32_t last;
static bool can_reply, playing, ringing;
static int zone;
static bool capture(const char *s)
{
    assert(strlen(s) < sizeof out && s[strlen(s) - 1] == '\n');
    strcpy(out, s);
    writes++;
    return true;
}
static void clock_set(int64_t epoch, int tz)
{
    assert(epoch == 1900000000);
    zone = tz;
}
void phone_note(uint32_t id, const char *src, const char *title, const char *body, int h, int m, bool reply)
{
    received++;
    last = id;
    can_reply = reply;
    assert(src && title && body && h >= 0 && m >= 0);
}
void phone_note_gone(uint32_t id)
{
    removed++;
    last = id;
}
void phone_link(int state, int n)
{
    (void)n;
    assert(gb_on() == (state == PHONE_ON));
}
void phone_track(const char *song, const char *artist, int length, float pos, bool active)
{
    (void)artist;
    (void)pos;
    playing = active;
    if (song)
        assert(!strcmp(song, "Hello") && length == 96);
}
void phone_call(uint32_t id, const char *name, const char *hint)
{
    (void)hint;
    ringing = id != 0;
    if (ringing)
        assert(name && *name);
}
static void feed(const char *s)
{
    for (int k = 1; *s; k = k % 7 + 1) {
        int n = (int)strlen(s);
        if (n > k)
            n = k;
        gb_feed(s, n);
        s += n;
    }
}
#define LINE(s) feed("\020GB(" s ")\r\n")
int main(void)
{
    gb_host_t host = {.send = capture, .set_time = clock_set};
    gb_start(&host);
    assert(!gb_on() && !gb_command(PHONE_NEXT, 0));
    LINE("{\"t\":\"notify\",\"id\":9}");
    assert(!received);
    gb_battery(74, true);
    gb_link(true);
    assert(writes == 2 && strstr(out, "\"bat\":74"));
    feed("setTime(1900000000);E.setTimeZone(5.5)\n");
    assert(zone == 330);
    LINE("{\"t\":\"notify\",\"id\":8,\"src\":\"Mail\",\"body\":\"OK\"}");
    assert(received == 1 && !can_reply && !gb_quick_reply(8, "No"));
    assert(gb_command(PHONE_NOTE_OPEN, 8) && strstr(out, "\"OPEN\""));
    LINE("{\"t\":\"notify\",\"id\":-8,\"src\":\"Telegram\",\"reply\":true,\"body\":\"Hi\"}");
    assert(received == 2 && can_reply && last == (uint32_t)-8);
    assert(gb_quick_reply(last, "Да") && strstr(out, "\"id\":-8") &&
           strstr(out, "\"msg\":\"\\u0414\\u0430\""));
    assert(!gb_quick_reply(last, "again"));
    LINE("{\"t\":\"notify\",\"id\":14,\"reply\":true}");
    LINE("{\"t\":\"notify-\",\"id\":14}");
    assert(removed == 1 && !gb_quick_reply(14, "late"));
    LINE("{\"t\":\"notify\",\"id\":41,\"reply\":true}");
    LINE("{\"t\":\"notify\",\"id\":41,\"body\":\"\\u041a\\u041e\\u0414\",\"reply\":true}");
    assert(removed == 2 && received == 4 && !gb_quick_reply(41, "no"));
    assert(gb_sensitive("T-BANK") && gb_sensitive("Пароль") && gb_sensitive("8041") && !gb_sensitive("три"));
    LINE("{\"t\":\"nav\",\"instr\":\"Turn left\",\"distance\":91,\"eta\":\"12:30\"}");
    assert(gb_route()->active && gb_route()->meters == 91 && !strcmp(gb_route()->eta, "12:30"));
    LINE("{\"t\":\"nav\",\"instr\":\"Main St\",\"distance\":\"966yd\"}");
    assert(!strcmp(gb_route()->distance, "966yd"));
    LINE("{\"t\":\"nav\"}");
    assert(!gb_route()->active);
    LINE("{\"t\":\"calendar\",\"id\":2,\"timestamp\":4020000000,\"title\":\"Tea\"}");
    LINE("{\"t\":\"calendar\",\"id\":1,\"timestamp\":4010000000,\"title\":\"Call\"}");
    assert(gb_event(0) && gb_event(1) && !gb_event(2) && gb_event(0)->id == 1);
    LINE("{\"t\":\"force_calendar_sync_start\"}");
    assert(strstr(out, "\"ids\":[1,2]"));
    LINE("{\"t\":\"calendar-\",\"id\":1}");
    assert(!gb_event(1) && gb_event(0)->id == 2);
    LINE("{\"t\":\"calendar\",\"id\":2,\"timestamp\":4000000000,\"title\":\"Lunch\"}");
    assert(!strcmp(gb_event(0)->label, "Lunch") && !gb_event(1));
    for (int i = 1; i <= 16; i++) {
        char s[120];
        snprintf(s, sizeof s, "GB({\"t\":\"calendar\",\"id\":%d,\"timestamp\":%d000000})\n", i, 4030 - i);
        feed(s);
    }
    assert(gb_event(11) && !gb_event(12) && gb_event(0)->id == 16);
    LINE("{\"t\":\"alarm\",\"d\":[{\"h\":8,\"m\":32,\"rep\":1},{\"h\":9,\"m\":1}]}");
    LINE("{\"t\":\"alarm\",\"d\":[{\"h\":24,\"m\":1}]}");
    const gb_alarm_t *a;
    assert(gb_alarms(&a) == 2 && a[0].rep == 1 && a[1].on);
    gb_alarm_fired(0);
    gb_alarm_fired(1);
    assert(a[0].on && !a[1].on);
    LINE("{\"t\":\"weather\",\"temp\":295,\"uv\":2,\"wind\":3}");
    assert(gb_weather()->have && gb_weather()->temp_c == 22 && gb_weather()->uv == 2);
    LINE("{\"t\":\"musicinfo\",\"track\":\"Hello\",\"dur\":96}");
    LINE("{\"t\":\"musicstate\",\"state\":\"play\",\"position\":7}");
    assert(playing && gb_command(PHONE_PLAY_PAUSE, 0) && strstr(out, "\"pause\""));
    LINE("{\"t\":\"call\",\"cmd\":\"incoming\",\"name\":\"Test\"}");
    assert(ringing && gb_command(PHONE_CALL_DECLINE, 0) && !ringing && strstr(out, "REJECT"));
    assert(!gb_command(PHONE_CALL_ANSWER, 0));
    LINE("{\"t\":\"act\",\"stp\":true,\"int\":1}");
    assert(gb_activity_seconds() == 5);
    gb_steps(21);
    assert(strstr(out, "\"stp\":21"));
    LINE("{\"t\":\"find\",\"n\":true}");
    assert(gb_finding());
    gb_found();
    assert(!gb_finding());
    char junk[4500];
    memset(junk, 'a', sizeof junk);
    gb_feed(junk, sizeof junk);
    LINE("{\"t\":\"notify\",\"id\":4,\"reply\":true}");
    assert(!gb_quick_reply(4, "oversize"));
    LINE("{\"t\":\"notify\",\"id\":5,\"reply\":true}");
    assert(can_reply && last == 5);
    gb_link(false);
    gb_link(true);
    assert(!gb_event(0) && !gb_weather()->have && !gb_quick_reply(5, "late") && gb_activity_seconds() == 600);
    puts("Android: transport, privacy, replies, navigation, calendar, alarms, audio controls and reconnect "
         "OK");
}
