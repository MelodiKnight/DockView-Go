// What the module writes for people to read: the log, and the status file for the app and the overlay.
#pragma once
#include <stdbool.h>

long long clock_now(void);                   // seconds, by the console's own clock
void journal_start(void);
__attribute__((format(printf, 1, 2))) void note(const char *text, ...);      // never a token, never the webhook link

// state: live, idle, error, login or off
void status_say(const char *state, const char *text);
void status_alive(void);                     // writes it again once a minute, so the app knows that the module runs
extern char status_icon[200];
extern long long status_clock_off;
