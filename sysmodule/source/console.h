// What the console tells: the open game, what is in front, dock, battery, internet, sleep.
#pragma once
#include <stdbool.h>
#include "card.h"

void console_open(void);
Seen console_look(void);
long long console_minutes(uint64_t game);        // played in total, by the console's own count
bool console_online(void);
bool console_on_battery(void);

// The icon of a game as a link Discord can open.
typedef enum { Icon_None, Icon_Ready, Icon_New } IconState;      // new: icon_send_new would send it
IconState icon_find(uint64_t game, char *url, size_t size);
bool icon_send_new(uint64_t game, char *url, size_t size);       // takes some seconds

// Sleep. The console waits for us, but not long.
typedef enum { Power_Same, Power_Sleep, Power_Off, Power_Awake } Power;
Power power_wait(int ms);                        // waits so long, or until something happens. ms < 0: only until then
void power_ready(void);                          // after Power_Sleep and Power_Off: now it may
