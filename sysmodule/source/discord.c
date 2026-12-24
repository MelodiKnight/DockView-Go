#include "discord.h"

#include <time.h>
#include "config.h"
#include "discord_api.h"
#include "journal.h"

char discord_why[200];

static char *login, *access_key;                 // the lasting one from the SD card, and the one for a few days made with it
static long long access_ends;
static char *refused;                            // a login that Discord no longer takes: don't ask again and again
static long patience = 10;                       // seconds for one request

void discord_hurry(bool on) { patience = on ? 3 : 10; }

static void set_text(char **to, const char *s) {
    char *copy = s && *s ? strdup(s) : NULL;
    if (*to) memset(*to, 0, strlen(*to));
    free(*to);
    *to = copy;
}

static bool same_text(const char *a, const char *b) { return a && b && !strcmp(a, b); }

static bool problem(const char *what, const Reply *r) {
    static char before[sizeof(discord_why)];
    if (r && r->http) snprintf(discord_why, sizeof(discord_why), "Discord didn't accept it (%.150s)", r->why);
    else if (r) snprintf(discord_why, sizeof(discord_why), "Can't reach Discord: %.150s", r->why);
    else snprintf(discord_why, sizeof(discord_why), "%s", what);
    if (strcmp(before, discord_why)) note("%s: %s", what, discord_why);       // once, not every 30 seconds
    memcpy(before, discord_why, sizeof(before));
    return false;
}

// The console's clock against Discord's, after every answer
static void clock_check(void) {
    static long long used;
    if (!discord_time || discord_time == used) return;
    used = discord_time;
    const long long off = discord_time - clock_now();
    const long long moved = off > status_clock_off ? off - status_clock_off : status_clock_off - off;
    if (moved < 5) return;
    status_clock_off = off;
    note("The console's clock is %lld seconds off", off);
}

static Reply talk(const char *path, Kind kind, const char *data, const char *token) {
    Reply r = ask(path, kind, data, token, patience);
    clock_check();
    return r;
}

// --- the login ----------------------------------------------------------------------------------

static bool login_file(char *out, size_t size) {
    FILE *f = fopen(TOKEN_PATH, "r");
    out[0] = 0;
    if (!f) return false;
    if (!fgets(out, (int)size, f)) out[0] = 0;
    fclose(f);
    out[strcspn(out, "\r\n")] = 0;
    return out[0] != 0;
}

bool discord_logged_in(void) { char c[4]; return login_file(c, sizeof(c)); }

// Every answer brings a new login, and the old one stops working. Not written when the app has just removed the file.
static void login_store(const char *next) {
    set_text(&login, next);
    if (!discord_logged_in()) return;
    FILE *f = fopen(TOKEN_PATH, "w");
    if (!f) { note("The new login can't be written to the SD card"); return; }
    fputs(login, f);
    fclose(f);
}

static bool access_get(void) {
    char file[1024];
    if (login_file(file, sizeof(file)) && !same_text(file, login)) {        // new, or the app has used it for its test
        set_text(&login, file);
        access_ends = 0;
    }
    memset(file, 0, sizeof(file));
    if (!login) return problem("Not logged in", NULL);
    if (access_key && clock_now() < access_ends) return true;
    if (same_text(login, refused)) return problem("Your login has ended. Open DockView Go and log in again.", NULL);

    const size_t size = strlen(login) + 120;
    char *form = malloc(size);
    if (!form) return problem("Out of memory", NULL);
    snprintf(form, size, "client_id=" DISCORD_CLIENT_ID "&grant_type=refresh_token&refresh_token=%s", login);
    Reply r = talk("/oauth2/token", As_Form, form, NULL);
    memset(form, 0, size);
    free(form);
    const char *key = field(&r, NULL, "access_token"), *next = field(&r, NULL, "refresh_token");
    const bool ok = good(&r) && key[0];
    if (ok) {
        set_text(&access_key, key);
        const long long lasts = atoll(field(&r, NULL, "expires_in"));
        access_ends = clock_now() + (lasts > 1200 ? lasts - 600 : 600);
        if (next[0]) login_store(next);
        note("Logged in to Discord");
    } else if (!strcmp(field(&r, NULL, "error"), "invalid_grant")) {
        set_text(&refused, login);
        problem("Your login has ended. Open DockView Go and log in again.", NULL);
    } else problem("Logging in did not work", &r);
    reply_free(&r);
    return ok;
}

// A question that needs the login. When Discord says "who are you?", once more with a new key.
static Reply ask_as_user(const char *path, json_object *what) {
    Reply r;
    memset(&r, 0, sizeof(r));
    for (int go = 0; go < 2; go++) {
        if (!access_get()) return r;
        r = talk(path, As_Json, json_object_to_json_string_ext(what, JSON_C_TO_STRING_PLAIN), access_key);
        if (r.http != 401 || go) break;
        reply_free(&r);
        access_ends = 0;
    }
    if (r.http == 401) access_ends = 0;
    return r;
}

// --- every status we have made ----------------------------------------------------------------------
//
// Each has a key, and only with that key it can be taken away. They are on the SD card too, one per line, so that
// nothing stays on Discord after the console was switched off.

#define KEYS 16
#define KEY_LONGEST 2048
static char *keys[KEYS];                         // oldest first; the last one may be on Discord now
static int n_keys;
static bool keys_read, showing;

static void keys_write(void) {
    if (!n_keys) { remove(SESSIONS_PATH); return; }
    FILE *f = fopen(SESSIONS_PATH, "w");
    if (!f) return;
    for (int i = 0; i < n_keys; i++) fprintf(f, "%s\n", keys[i]);
    fclose(f);
}

static void key_drop(int i) {
    set_text(&keys[i], NULL);
    memmove(&keys[i], &keys[i + 1], sizeof(keys[0]) * (size_t)(KEYS - 1 - i));
    keys[KEYS - 1] = NULL;
    n_keys--;
}

static void key_add(const char *key) {
    if (n_keys == KEYS) key_drop(0);
    set_text(&keys[n_keys], key);
    if (keys[n_keys]) n_keys++;
}

static void keys_load(void) {
    static char row[KEY_LONGEST + 2];
    bool whole = true;                           // false: in the middle of a row that is too long to be a key
    if (keys_read) return;
    keys_read = true;
    FILE *f = fopen(SESSIONS_PATH, "r");
    while (f && fgets(row, sizeof(row), f)) {
        const size_t n = strcspn(row, "\r\n");
        const bool ends = row[n] != 0 || feof(f), start = whole;
        whole = ends;
        row[n] = 0;
        bool clean = start && ends && n >= 8;
        for (size_t i = 0; i < n && clean; i++) clean = row[i] > ' ' && row[i] < 127;
        if (clean) key_add(row);
    }
    if (f) fclose(f);
}

typedef enum { Key_Gone, Key_Stays, Key_Unknown } KeyResult;     // unknown: no answer, so the others can wait too

static KeyResult key_delete(int i) {
    json_object *o = json_object_new_object();
    json_object_object_add(o, "token", json_object_new_string(keys[i]));
    Reply r = ask_as_user("/users/@me/headless-sessions/delete", o);
    json_object_put(o);
    const bool gone = good(&r) || r.http == 400 || r.http == 404;           // or Discord has already forgotten it
    if (!gone && r.why[0]) problem("The old status can't be taken away now", &r);
    const KeyResult is = gone ? Key_Gone : r.http ? Key_Stays : Key_Unknown;
    if (gone) { key_drop(i); keys_write(); }
    reply_free(&r);
    return is;
}

bool discord_clear(void) {
    keys_load();
    if (!showing) return true;
    showing = false;                             // if it doesn't work now, discord_tidy does it later
    return key_delete(n_keys - 1) == Key_Gone;
}

bool discord_tidy(void) {
    keys_load();
    int gone = 0, i = 0;
    while (i < n_keys - showing) {
        const KeyResult is = key_delete(i);
        if (is == Key_Unknown) break;
        if (is == Key_Gone) gone++;
        else i++;
    }
    const int left = n_keys - showing;
    if (gone || left) note("Old statuses: %d taken away, %d left for later", gone, left);
    return !left;
}

// --- showing ---------------------------------------------------------------------------------------------

static void text(json_object *o, const char *name, const char *value) { json_object_object_add(o, name, json_object_new_string(value)); }

static bool post(const Card *card, const char *tail, const char *icon, bool same_one) {
    char line[128 + 1];
    snprintf(line, sizeof(line), "%s%s", card->line, tail);
    if (!access_get()) return false;
    if (card->since && !discord_time) {          // the timer needs the right time
        Reply r = talk("/gateway", As_Json, NULL, NULL);
        reply_free(&r);
    }

    json_object *body = json_object_new_object(), *list = json_object_new_array(), *a = json_object_new_object();
    text(a, "application_id", DISCORD_CLIENT_ID);
    text(a, "type", "0");
    text(a, "flags", "0");
    text(a, "platform", "desktop");
    text(a, "name", card->name);
    text(a, "state", line);
    if (card->since) {
        const long long now = clock_now();
        long long start = card->since < now ? card->since : now;
        start += status_clock_off;
        json_object *times = json_object_new_object();
        json_object_object_add(times, "start", json_object_new_int64(start * 1000));
        json_object_object_add(a, "timestamps", times);
    }
    if (icon[0]) {
        json_object *pictures = json_object_new_object();
        text(pictures, "large_image", icon);
        json_object_object_add(a, "assets", pictures);
    }
    json_object_array_add(list, a);
    json_object_object_add(body, "activities", list);
    if (same_one) text(body, "token", keys[n_keys - 1]);

    Reply r = ask_as_user("/users/@me/headless-sessions", body);
    json_object_put(body);
    const char *key = field(&r, NULL, "token");
    const bool ok = good(&r) && key[0];
    if (ok) {
        if (!showing || !same_text(key, keys[n_keys - 1])) { key_add(key); keys_write(); }
        showing = true;
        discord_why[0] = 0;
    } else if (good(&r)) problem("Discord sent a strange answer", NULL);
    else if (r.http || r.why[0]) problem("The status was not taken", &r);
    reply_free(&r);
    return ok;
}

bool discord_show(const Card *card, const char *tail, const char *icon) {
    const bool was = showing;
    discord_clear();
    if (was) wait_ms(2000);                      // Discord needs a moment, or it takes the new one for the old one
    return post(card, tail, icon, false);
}

bool discord_keep(const Card *card, const char *tail, const char *icon) {
    if (showing && post(card, tail, icon, true)) return true;
    return discord_show(card, tail, icon);
}

void discord_logout(void) {
    // the file is gone, but we still have the login, and need it one last time
    discord_clear();
    discord_tidy();
    if (login) {
        const size_t size = strlen(login) + 120;
        char *form = malloc(size);
        if (form) {
            snprintf(form, size, "client_id=" DISCORD_CLIENT_ID "&token_type_hint=refresh_token&token=%s", login);
            Reply r = talk("/oauth2/token/revoke", As_Form, form, NULL);
            if (good(&r)) note("Logged out of Discord");
            else problem("Discord did not hear the logout", &r);
            reply_free(&r);
            memset(form, 0, size);
            free(form);
        }
    }
    set_text(&login, NULL);
    set_text(&access_key, NULL);
    set_text(&refused, NULL);
    access_ends = 0;
}
