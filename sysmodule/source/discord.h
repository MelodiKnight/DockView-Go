// The status on Discord.
//
// Discord keeps a status until it is taken away, or until nothing was heard for about 20 minutes. Setting it like this
// ("headless-sessions") is not in Discord's public documentation.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "card.h"

bool discord_logged_in(void);                    // the app has left a login on the SD card
extern char discord_why[200];                    // the last problem, in words for the user

// tail: added to the line. icon: a link, or "". Takes the old status away first: otherwise Discord keeps its timer and picture.
bool discord_show(const Card *card, const char *tail, const char *icon);
bool discord_keep(const Card *card, const char *tail, const char *icon);        // the same status again, so that it stays
bool discord_clear(void);
bool discord_tidy(void);                         // takes away old ones, from before a restart for example. true: all gone
void discord_logout(void);                       // after the app has removed the login
void discord_hurry(bool on);                     // the console is about to sleep

void wait_ms(int ms);                            // main.c, or the test
