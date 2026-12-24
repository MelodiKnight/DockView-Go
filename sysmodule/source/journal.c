#include "journal.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <switch.h>
#include "config.h"

#define LOG_MOST (96 * 1024)

long long clock_now(void) {
    u64 t = 0;
    timeGetCurrentTime(TimeType_Default, &t);
    return (long long)t;
}

void journal_start(void) {
    remove(LOG_PATH);
    note("DockView Go %s has started", GO_VERSION);
}

void note(const char *text, ...) {
    TimeCalendarTime t = {0};
    TimeCalendarAdditionalInfo more;
    FILE *f = fopen(LOG_PATH, "a");
    if (!f) return;
    if (ftell(f) > LOG_MOST) f = freopen(LOG_PATH, "w", f);        // weeks without a restart
    if (!f) return;
    timeToCalendarTimeWithMyRule((u64)clock_now(), &t, &more);
    fprintf(f, "%02d:%02d:%02d  ", t.hour, t.minute, t.second);
    va_list args;
    va_start(args, text);
    vfprintf(f, text, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}

char status_icon[200];
long long status_clock_off;
static char state_now[12], text_now[220], icon_then[200];
static long long written;

static void status_write(void) {
    FILE *f = fopen(STATUS_PATH, "w");
    written = clock_now();
    if (!f) { written = 0; return; }           // DockView's module may be reading it: again in a moment
    fprintf(f, "%lld\n%s\n%s\n%s\n%lld\n", written, state_now, text_now, status_icon, status_clock_off);
    fclose(f);
}

void status_say(const char *state, const char *text) {
    if (!strcmp(state, state_now) && !strcmp(text, text_now) && !strcmp(icon_then, status_icon)) return;
    snprintf(state_now, sizeof(state_now), "%s", state);
    snprintf(text_now, sizeof(text_now), "%s", text);
    text_now[strcspn(text_now, "\r\n")] = 0;                       // the name of a game may have two lines
    snprintf(icon_then, sizeof(icon_then), "%s", status_icon);
    status_write();
}

void status_alive(void) {
    const long long since = clock_now() - written;
    if (state_now[0] && (since >= 60 || since < 0)) status_write();
}
