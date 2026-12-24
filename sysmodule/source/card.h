// Decides what Discord shows. No console and no internet in here, so tests/ can check all of it on a PC.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "settings.h"

// Nintendo's album. With Atmosphere it opens the Homebrew Menu, so a .nro runs under this id too.
#define ALBUM_ID 0x010000000000100DULL

typedef enum { On_Game, On_Home, On_Shop, On_User, On_Web, On_Mii, On_Album, On_Sleep, On_Dialog, On_Overlay } Place;

// One line of the console's own diary: something came to the front, or left it. Oldest first.
typedef struct { Place place; uint8_t applet; bool front; uint64_t program; } Move;
Place place_now(const Move *move, int n, uint64_t game);

// What the console is doing at this moment
typedef struct {
    uint64_t game;             // open, even when it waits in the background. 0 = none
    const char *name;
    bool homebrew;             // the Homebrew Menu or a .nro is in front
    Place place;
    bool docked;
} Seen;

// Seconds really played. It adds up what passed between two looks, so sleeping or a wrong clock can't break it.
typedef struct {
    uint64_t game;
    long long played, homebrew;
    enum { Count_Nothing, Count_Game, Count_Homebrew } counts;
    Place place;
    long long place_since;     // without a game: when this screen was opened
    long long last;
} Playtime;
void playtime_look(Playtime *t, const Seen *seen, long long now);
void playtime_pause(Playtime *t, long long now);         // before sleeping

// What Discord should show
typedef struct {
    bool hidden;               // nothing at all; note says why
    bool playing;
    uint64_t game;             // for icon and total playtime. 0 = neither
    char name[129];            // Discord takes 128
    char line[120];
    long long since;           // for the timer. 0 = none
    bool icon, total;          // wanted
    char note[200];            // for the app: what is shown, or why nothing is
} Card;
Card card_make(const Seen *seen, const Playtime *t, const Settings *s, long long now);
bool card_same(const Card *a, const Card *b);
void card_total(char *out, size_t size, long long minutes);    // " · 152 h total"

// Opening a menu for a second should not reach Discord. A new game should, at once.
typedef struct { Card shown, maybe; bool any; } Choice;
bool choice_take(Choice *c, const Card *now);                  // true: show c->shown now
