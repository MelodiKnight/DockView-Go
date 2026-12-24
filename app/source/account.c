#include "account.h"

#include <stdlib.h>
#include <time.h>
#include "config.h"
#include "discord_api.h"

static long now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long)t.tv_sec;
}

// --- what is on the SD card ----------------------------------------------------------------

static bool put(const char *path, const char *text) {
    FILE *f = fopen(path, "w");
    if (!f) return false;
    const bool ok = fputs(text, f) >= 0;
    return fclose(f) == 0 && ok;
}

static void get(const char *path, char *out, size_t size) {
    FILE *f = fopen(path, "r");
    size_t n = f ? fread(out, 1, size - 1, f) : 0;
    if (f) fclose(f);
    out[n] = 0;
    out[strcspn(out, "\r\n")] = 0;
}

bool account_there(void) { char c[8]; get(TOKEN_PATH, c, sizeof(c)); return c[0] != 0; }
void account_name(char *name, size_t size) { get(USER_PATH, name, size); }

// The module sees that the login is gone and takes the status away.
void account_forget(void) { remove(TOKEN_PATH); remove(USER_PATH); }

// --- logging in --------------------------------------------------------------------------------
//
// Discord gives a code. The user says yes on a phone, and meanwhile we ask every few seconds.

bool login_begin(Login *l, char *why, size_t why_size) {
    memset(l, 0, sizeof(*l));
    Reply r = ask("/oauth2/device/authorize", As_Form, "client_id=" DISCORD_CLIENT_ID "&scope=openid%20sdk.social_layer_presence", NULL, 20);
    snprintf(l->device, sizeof(l->device), "%s", field(&r, NULL, "device_code"));
    snprintf(l->code, sizeof(l->code), "%s", field(&r, NULL, "user_code"));
    snprintf(l->link, sizeof(l->link), "%s", field(&r, NULL, "verification_uri_complete"));
    const int every = atoi(field(&r, NULL, "interval")), lasts = atoi(field(&r, NULL, "expires_in"));
    l->every = every >= 2 ? every : 5;
    l->ask_at = now() + l->every;
    l->ends_at = now() + (lasts > 0 ? lasts : 300);
    const bool ok = good(&r) && l->device[0] && l->code[0] && !strncmp(l->link, "https://discord.com/", 20);
    if (!ok) snprintf(why, why_size, "%s", r.why[0] ? r.why : "strange answer");
    reply_free(&r);
    return ok;
}

static bool login_keep(const Reply *r, char *name, size_t size) {
    const char *stay = field(r, NULL, "refresh_token"), *token = field(r, NULL, "access_token");
    if (!stay[0] || !token[0] || !put(TOKEN_PATH, stay)) return false;
    Reply me = ask("/oauth2/@me", As_Form, NULL, token, 20);
    const char *shown = field(&me, "user", "global_name");
    if (!shown[0]) shown = field(&me, "user", "username");
    snprintf(name, size, "%s", shown[0] ? shown : "Discord");
    reply_free(&me);
    put(USER_PATH, name);
    return true;
}

LoginResult login_ask(Login *l, char *name, size_t size) {
    if (now() >= l->ends_at) return Login_Refused;
    if (now() < l->ask_at) return Login_Waiting;
    LoginResult is = Login_Waiting;
    char form[2048];
    CURL *c = curl_easy_init();
    char *device = c ? curl_easy_escape(c, l->device, 0) : NULL;
    if (device) {
        snprintf(form, sizeof(form), "client_id=" DISCORD_CLIENT_ID "&grant_type=urn%%3Aietf%%3Aparams%%3Aoauth%%3Agrant-type%%3Adevice_code&device_code=%s", device);
        Reply r = ask("/oauth2/token", As_Form, form, NULL, 20);
        const char *error = field(&r, NULL, "error");
        if (good(&r)) is = login_keep(&r, name, size) ? Login_Ok : Login_Refused;
        else if (!strcmp(error, "slow_down")) l->every += 5;
        else if (error[0] && strcmp(error, "authorization_pending")) is = Login_Refused;
        reply_free(&r);
        curl_free(device);
        memset(form, 0, sizeof(form));
    }
    if (c) curl_easy_cleanup(c);
    l->ask_at = now() + l->every;
    return is;
}

// --- the test ------------------------------------------------------------------------------------

static char test_token[1200], test_session[1200];

static bool step(Report *r, const Reply *a, const char *worked) {
    if (good(a)) report_say(r, Tone_Good, "%s", worked);
    else report_say(r, Tone_Bad, "That didn't work: %s", a->why[0] ? a->why : "no answer");
    return good(a);
}

void test_begin(Report *r) {
    test_end();
    char stay[1024], form[1400], name[64];
    get(TOKEN_PATH, stay, sizeof(stay));
    if (!stay[0]) { report_say(r, Tone_Warn, "You are not logged in. Open Account first."); return; }

    report_say(r, Tone_Normal, "Asking Discord for access...");
    snprintf(form, sizeof(form), "client_id=" DISCORD_CLIENT_ID "&grant_type=refresh_token&refresh_token=%s", stay);
    Reply a = ask("/oauth2/token", As_Form, form, NULL, 20);
    const char *next = field(&a, NULL, "refresh_token");
    if (good(&a) && next[0]) put(TOKEN_PATH, next);         // every login token works once, so the module needs the new one
    snprintf(test_token, sizeof(test_token), "%s", field(&a, NULL, "access_token"));
    const bool in = step(r, &a, "Discord knows this console.");
    if (a.http == 400 || a.http == 401) report_say(r, Tone_Warn, "The login is no longer valid. Log out and in again on the Account page.");
    reply_free(&a);
    memset(form, 0, sizeof(form));
    memset(stay, 0, sizeof(stay));
    if (!in) return;

    report_say(r, Tone_Normal, "Looking up your account...");
    a = ask("/oauth2/@me", As_Form, NULL, test_token, 20);
    snprintf(name, sizeof(name), "This is %s.", field(&a, "user", "username"));
    step(r, &a, name);
    reply_free(&a);

    report_say(r, Tone_Normal, "Showing a test status...");
    a = ask("/users/@me/headless-sessions", As_Json,
            "{\"activities\":[{\"application_id\":\"" DISCORD_CLIENT_ID "\",\"type\":\"0\",\"platform\":\"desktop\","
            "\"name\":\"DockView Go test\",\"state\":\"on Nintendo Switch\"}]}", test_token, 20);
    snprintf(test_session, sizeof(test_session), "%s", field(&a, NULL, "token"));
    if (step(r, &a, "Your profile shows \"DockView Go test\" now, until you go back.")) {
        report_say(r, Tone_Normal, "If you see it, Discord works.");
        report_say(r, Tone_Normal, "If not: in Discord, open Settings > Activity Privacy and share your activity.");
    }
    reply_free(&a);
}

void test_end(void) {
    if (test_session[0]) {
        json_object *o = json_object_new_object();
        json_object_object_add(o, "token", json_object_new_string(test_session));
        Reply r = ask("/users/@me/headless-sessions/delete", As_Json, json_object_to_json_string(o), test_token, 20);
        reply_free(&r);
        json_object_put(o);
    }
    memset(test_session, 0, sizeof(test_session));
    memset(test_token, 0, sizeof(test_token));
}
