#include "card.h"

#include <stdio.h>
#include <string.h>

// The newest line about each program tells how it is now. So: go back in time, and the first one that is in front is it.
Place place_now(const Move *move, int n, uint64_t game) {
    bool known = !game;
    Place found = On_Overlay;                                      // = not found yet
    for (int i = 0; i < n; i++) known |= move[i].place == On_Game && move[i].program == game;
    if (!known) return On_Game;                                    // the diary doesn't know it, so don't guess
    for (int i = n - 1; i >= 0 && found == On_Overlay; i--) {
        const Move *m = &move[i];
        bool newer = false;
        for (int k = i + 1; k < n && !newer; k++) newer = move[k].applet == m->applet && (m->place != On_Game || move[k].program == m->program);
        if (newer || !m->front || m->place == On_Overlay) continue;
        if (m->place == On_Game && m->program != game) continue;   // from before a restart
        found = m->place;
    }
    if (found == On_Dialog) return game ? On_Game : On_Home;       // a keyboard or a user list belongs to the game
    return found == On_Overlay ? On_Home : found;
}

// --- time ------------------------------------------------------------------------------------

#define LONGEST_GAP 120        // between two looks; sending something can take a while

static void count(Playtime *t, long long now) {
    long long passed = now - t->last;
    if (passed < 0 || !t->last) passed = 0;
    if (passed > LONGEST_GAP) passed = LONGEST_GAP;
    if (t->counts == Count_Game) t->played += passed;
    if (t->counts == Count_Homebrew) t->homebrew += passed;
    t->last = now;
}

void playtime_look(Playtime *t, const Seen *seen, long long now) {
    count(t, now);
    if (seen->game != t->game) { t->game = seen->game; t->played = 0; }
    if (!seen->homebrew) t->homebrew = 0;
    t->counts = seen->homebrew ? Count_Homebrew : seen->game && seen->place == On_Game ? Count_Game : Count_Nothing;
    if (seen->game || seen->homebrew) t->place_since = 0;
    else if (!t->place_since || t->place != seen->place) t->place_since = now;
    t->place = seen->place;
}

void playtime_pause(Playtime *t, long long now) {
    count(t, now);
    t->counts = Count_Nothing;
    t->place_since = 0;
}

// --- the card -----------------------------------------------------------------------------------

static const struct { const char *name, *during; } PLACE[] = {
    [On_Game]  = { "HOME Menu",       "HOME Menu" },
    [On_Home]  = { "HOME Menu",       "HOME Menu" },
    [On_Shop]  = { "Nintendo eShop",  "Nintendo eShop" },
    [On_User]  = { "User Page",       "user page" },
    [On_Web]   = { "Web Browser",     "web browser" },
    [On_Mii]   = { "Mii Maker",       "Mii Maker" },
    [On_Album] = { "Album",           "Album" },
    [On_Sleep] = { "Sleep Mode",      "sleep mode" },
};

// Real titles have ids that start with 01. Forwarders and installed homebrew make theirs up.
static bool from_nintendo(uint64_t id) { return id >> 56 == 0x01 && id >= 0x0100000000010000ULL; }

static Card nothing(const char *why) {
    Card c;
    memset(&c, 0, sizeof(c));
    c.hidden = true;
    snprintf(c.note, sizeof(c.note), "%s", why);
    return c;
}

Card card_make(const Seen *seen, const Playtime *t, const Settings *s, long long now) {
    const bool playing = seen->homebrew || (seen->game && seen->place == On_Game), paused = seen->game && !playing;
    const char *where = seen->docked ? " · Docked" : " · Handheld";
    if (!s->on[Set_Enabled]) return nothing("Turned off in DockView Go");
    if (paused && !s->on[Set_Paused]) return nothing("Game in the background, hidden in the settings");
    if (!playing && !paused && !s->on[Set_Screens]) return nothing("No game open, hidden in the settings");

    Card c;
    memset(&c, 0, sizeof(c));
    c.playing = playing;
    if (!playing && !paused) {
        snprintf(c.name, sizeof(c.name), "%s", PLACE[seen->place].name);
        snprintf(c.line, sizeof(c.line), "on Nintendo Switch%s", s->on[Set_Dock] ? where : "");
        snprintf(c.note, sizeof(c.note), "%s", c.name);
        c.since = s->on[Set_Timer] ? t->place_since : 0;
        return c;
    }

    const bool named = s->on[Set_GameName];
    const long long played = seen->homebrew ? t->homebrew : t->played;
    c.game = seen->homebrew ? ALBUM_ID : seen->game;
    snprintf(c.name, sizeof(c.name), "%s", !named ? "Nintendo Switch" : seen->homebrew ? "Homebrew" : seen->name);
    c.icon = named && s->on[Set_Icon];
    if (paused) {
        snprintf(c.line, sizeof(c.line), "Paused · %s", PLACE[seen->place].during);
        if (s->on[Set_PausedTime]) snprintf(c.line + strlen(c.line), sizeof(c.line) - strlen(c.line), " · %lld:%02lld:%02lld", played / 3600, played / 60 % 60, played % 60);
        snprintf(c.note, sizeof(c.note), "%s (paused: %s)", c.name, PLACE[seen->place].during);
        return c;
    }
    snprintf(c.line, sizeof(c.line), "%s%s%s", named ? "on Nintendo Switch" : "Playing a game",
             named && s->on[Set_HbTag] && !from_nintendo(c.game) ? " (homebrew)" : "", s->on[Set_Dock] ? where : "");
    snprintf(c.note, sizeof(c.note), "%s", c.name);
    c.since = s->on[Set_Timer] ? now - played : 0;
    c.total = named && s->on[Set_Playtime] && !seen->homebrew;
    return c;
}

bool card_same(const Card *a, const Card *b) {
    const long long apart = a->since > b->since ? a->since - b->since : b->since - a->since;
    return a->hidden == b->hidden && a->playing == b->playing && a->game == b->game && a->icon == b->icon && a->total == b->total
        && !a->since == !b->since && apart < 60 && !strcmp(a->name, b->name) && !strcmp(a->line, b->line) && !strcmp(a->note, b->note);
}

void card_total(char *out, size_t size, long long minutes) {
    out[0] = 0;
    if (minutes >= 60) snprintf(out, size, " · %lld h total", minutes / 60);
    else if (minutes > 0) snprintf(out, size, " · %lld min total", minutes);
}

bool choice_take(Choice *c, const Card *now) {
    if (c->any && card_same(&c->shown, now)) { c->maybe = *now; return false; }
    const bool at_once = !c->any || (now->playing && now->game != c->shown.game), again = card_same(&c->maybe, now);
    c->maybe = *now;
    if (!at_once && !again) return false;
    c->shown = *now;
    c->any = true;
    return true;
}
