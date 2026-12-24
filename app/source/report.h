// Lines of text for the screens that show what is going on.
#pragma once
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "ui.h"

typedef struct Report {
    UiLine line[UI_LINES];
    int n;
    int done, total;                         // for the bar; total 0 = none
    void (*changed)(const struct Report *);  // called after every new line, to draw it
} Report;

static inline void report_clear(Report *r, void (*changed)(const Report *)) {
    memset(r, 0, sizeof(*r));
    r->changed = changed;
}

__attribute__((format(printf, 3, 4)))
static inline void report_say(Report *r, Tone tone, const char *text, ...) {
    if (r->n == UI_LINES) memmove(&r->line[0], &r->line[1], sizeof(r->line[0]) * --r->n);
    UiLine *l = &r->line[r->n++];
    memset(l, 0, sizeof(*l));
    l->tone = tone;
    va_list args;
    va_start(args, text);
    vsnprintf(l->text, sizeof(l->text), text, args);
    va_end(args);
    if (r->changed) r->changed(r);
}
