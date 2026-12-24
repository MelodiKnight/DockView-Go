// DockView Go (.nro): log in to Discord once, choose what to show, send icons.
//
// The background module keeps the status up to date on its own from then on. This file has the screens and what the
// buttons do; the rest is in account.c (Discord), health.c (is it working?), updater.c, phone.c and ui.c (drawing).

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <switch.h>
#include "account.h"
#include "config.h"
#include "health.h"
#include "phone.h"
#include "qrcodegen.h"
#include "report.h"
#include "settings.h"
#include "title_name.h"
#include "ui.h"
#include "updater.h"
#include "web.h"

static PadState pad;
static int language_place = -1;          // of the console's language in a title's table of names

// --- buttons and touch --------------------------------------------------------------

// Buttons pressed since the last call. A tap on a button at the bottom counts as that button; other taps go to *tap.
static u64 input(int *tap) {
    padUpdate(&pad);
    u64 down = padGetButtonsDown(&pad);
    HidTouchScreenState t = {0};
    bool touch = hidGetTouchScreenStates(&t, 1) > 0 && t.count > 0;
    *tap = ui_touch(touch, touch ? (int)t.touches[0].x : 0, touch ? (int)t.touches[0].y : 0);
    if (*tap >= Hit_Button) {
        switch (*tap - Hit_Button) {
        case 'A': down |= HidNpadButton_A; break;
        case 'B': down |= HidNpadButton_B; break;
        case 'X': down |= HidNpadButton_X; break;
        case 'Y': down |= HidNpadButton_Y; break;
        case '+': down |= HidNpadButton_Plus; break;
        case '-': down |= HidNpadButton_Minus; break;
        }
        *tap = Hit_None;
    }
    return down;
}

// --- the console's games ----------------------------------------------------------------

// Program ids of everything on the HOME Menu. free() them. NULL when the list can't be read.
static u64 *titles(s32 *count) {
    NsApplicationRecord *recs = malloc(sizeof(*recs) * 64);
    u64 *ids = calloc(1, sizeof(u64));
    s32 n = 0, got = 0;
    *count = 0;
    Result rc = 0;
    while (recs && ids && R_SUCCEEDED(rc = nsListApplicationRecord(recs, 64, n, &got)) && got > 0) {
        u64 *more = realloc(ids, sizeof(u64) * (n + got));
        if (!more) break;
        ids = more;
        for (s32 i = 0; i < got; i++) ids[n + i] = recs[i].application_id;
        n += got;
    }
    free(recs);
    if (!n && (!ids || R_FAILED(rc))) { free(ids); return NULL; }
    *count = n;
    return ids;
}

typedef struct {
    char name[128];
    UiGame game;
    int total, sent;             // titles on the console, and how many have an icon on Discord
    u64 strip[UI_STRIP];         // the first of those
    int strips, strip_ready;
} Library;

// The title's data. Returns the size of its icon, 0 = not there (anymore).
static size_t control(u64 id, NsApplicationControlData *c) {
    u64 actual = 0;
    if (R_FAILED(nsGetApplicationControlData(NsApplicationControlSource_Storage, id, c, sizeof(*c), &actual)) ||
        actual <= sizeof(c->nacp) || actual > sizeof(*c)) return 0;
    return actual - sizeof(c->nacp);
}

static void find_last_game(Library *lib, u64 *ids, s32 count) {
    ui_picture(0, NULL, 0);
    memset(&lib->game, 0, sizeof(lib->game));
    NsApplicationControlData *c = malloc(sizeof(*c));
    PdmLastPlayTime *when = calloc(count > 0 ? count : 1, sizeof(*when));
    s32 n = 0;
    bool pdm = R_SUCCEEDED(pdmqryInitialize());
    if (!c || !when || !pdm || R_FAILED(pdmqryQueryLastPlayTime(false, when, ids, count, &n))) n = 0;
    if (n > count) n = count;
    // the newest that is still on the console
    for (int go = 0; c && go < 8 && !lib->game.name; go++) {
        s32 best = -1;
        for (s32 i = 0; i < n; i++)
            if (when[i].application_id && when[i].timestamp_user && (best < 0 || when[i].timestamp_user > when[best].timestamp_user)) best = i;
        if (best < 0) break;
        u64 id = when[best].application_id;
        when[best].application_id = 0;
        size_t len = control(id, c);
        if (!len || !title_name(&c->nacp, language_place, lib->name, sizeof(lib->name))) continue;
        ui_picture(0, c->icon, len);
        lib->game.name = lib->name;
        lib->game.homebrew = !(id >> 56 == 0x01 && id >= 0x0100000000010000ULL);   // the same rule as the module
        PdmPlayStatistics st;
        if (R_SUCCEEDED(pdmqryQueryPlayStatisticsByApplicationId(id, false, &st))) lib->game.minutes = (int)(st.playtime / 60000000000ULL);
    }
    if (pdm) pdmqryExit();
    free(when);
    free(c);
}

// Which titles have an icon on Discord already.
static void find_sent(Library *lib, const u64 *ids, s32 count) {
    lib->total = count;
    lib->sent = lib->strips = lib->strip_ready = 0;
    for (int i = 1; i <= UI_STRIP; i++) ui_picture(i, NULL, 0);
    Hook h;
    if (!hook_load(&h)) return;
    json_object *o = icons_load(&h), *v;
    for (s32 i = 0; i < count; i++) {
        char app[17];
        snprintf(app, sizeof(app), "%016llx", (unsigned long long)ids[i]);
        if (!json_object_object_get_ex(o, app, &v)) continue;
        if (lib->strips < UI_STRIP) lib->strip[lib->strips++] = ids[i];
        lib->sent++;
    }
    json_object_put(o);
}

static void library_load(Library *lib, bool last_game) {
    s32 count = 0;
    u64 *ids = titles(&count);
    if (last_game) find_last_game(lib, ids, count);
    find_sent(lib, ids, count);
    free(ids);
}

// One picture per frame, so the menu does not stop.
static void library_step(Library *lib) {
    if (lib->strip_ready >= lib->strips) return;
    NsApplicationControlData *c = malloc(sizeof(*c));
    size_t len = c ? control(lib->strip[lib->strip_ready], c) : 0;
    lib->strip_ready++;
    if (len) ui_picture(lib->strip_ready, c->icon, len);
    free(c);
}

// The console's language: for the names of games, and for the menu until the user chooses one.
static Lang console_language(void) {
    char code[9] = "";
    u64 raw = 0;
    if (R_SUCCEEDED(setInitialize())) { setGetSystemLanguage(&raw); setExit(); }
    memcpy(code, &raw, 8);
    language_place = name_place(code);
    return strcmp(code, "ja") ? Lang_En : Lang_Ja;
}

// --- pages of text -------------------------------------------------------------------------

static const UiButton NO_BUTTONS[] = { { 0, NULL } };

static void draw_report(TextId title, const Report *r, bool newest, const UiButton *b) {
    ui_frame_begin();
    ui_lines(tr(title), r->line, r->n, newest, r->done, r->total, b);
    ui_frame_end();
}

// while they work; nothing but the icons can be stopped halfway
static void test_working(const Report *r)   { draw_report(T_TestTitle, r, true, NO_BUTTONS); }
static void update_working(const Report *r) { draw_report(T_UpdateTitle, r, true, NO_BUTTONS); }
static void icons_working(const Report *r) {
    const UiButton b[] = { { 'B', tr(T_Stop) }, { 0, NULL } };
    draw_report(T_IconsTitle, r, true, b);
}

// --- sending icons ---------------------------------------------------------------------------
//
// The module sends the icon of a game when it starts. This does it for all of them at once.

// Waits, but keeps looking at the buttons. True = the user wants to stop.
static bool wait_or_stop(int ms) {
    int tap;
    for (int t = 0; t < ms; t += 40) {
        if (input(&tap) & HidNpadButton_B) return true;
        svcSleepThread(40000000);
    }
    return false;
}

typedef enum { Icon_Same, Icon_Sent, Icon_Failed, Icon_Stop } IconResult;

static IconResult send_icon(const Hook *hook, u64 id, NsApplicationControlData *c, size_t len, bool again, Report *r) {
    char name[128] = "?", app[17], print[17] = "", known[200], picture[96], why[120];
    u8 sum[SHA256_HASH_SIZE];
    sha256CalculateHash(sum, c->icon, len);
    for (int i = 0; i < 8; i++) sprintf(print + 2 * i, "%02x", sum[i]);
    snprintf(app, sizeof(app), "%016lx", id);
    if (!again && icon_known(hook, app, print, known, sizeof(known))) return Icon_Same;
    title_name(&c->nacp, language_place, name, sizeof(name));
    for (int go = 1;; go++) {
        const long http = icon_send(hook, c->icon, len, picture, sizeof(picture), why, sizeof(why));
        if (http == 200) {
            icon_save(hook, app, print, picture);
            report_say(r, Tone_Good, "%s", name);
            return Icon_Sent;
        }
        if (http != 429 || go == 4) {
            report_say(r, Tone_Bad, "%s: %s", name, why);
            return http == 401 || http == 404 ? Icon_Stop : Icon_Failed;      // a wrong link is wrong for all of them
        }
        if (go == 1) report_say(r, Tone_Info, "Discord wants a short break...");
        if (wait_or_stop(15000)) return Icon_Stop;
    }
}

static void send_icons(Report *r, bool again) {
    Hook hook;
    s32 count = 0;
    report_clear(r, icons_working);
    if (!hook_load(&hook)) { report_say(r, Tone_Warn, "Add the webhook link first, on the Icons page."); return; }
    u64 *ids = titles(&count);
    NsApplicationControlData *c = malloc(sizeof(*c));
    int sum[4] = {0};
    bool stop = !ids || !c;
    if (stop) report_say(r, Tone_Bad, "The list of games can't be read.");
    r->total = count;
    for (s32 i = 0; i < count && !stop; i++) {
        r->done = i;
        const size_t len = control(ids[i], c);
        if (!len) continue;                                     // archived, or without an icon
        const IconResult is = send_icon(&hook, ids[i], c, len, again, r);
        sum[is]++;
        stop = is == Icon_Stop || (is != Icon_Same && wait_or_stop(1000));
    }
    if (!stop) r->done = count;
    free(c);
    free(ids);
    memset(&hook, 0, sizeof(hook));
    if (stop) report_say(r, Tone_Warn, "Stopped. %d icons were sent.", sum[Icon_Sent]);
    else if (sum[Icon_Failed]) report_say(r, Tone_Warn, "%d icons were sent, %d did not work.", sum[Icon_Sent], sum[Icon_Failed]);
    else if (sum[Icon_Sent]) report_say(r, Tone_Good, "Done. %d icons were sent.", sum[Icon_Sent]);
    else report_say(r, Tone_Good, "All icons are there already.");
}

// --- the screens -----------------------------------------------------------------------

typedef enum { Screen_Home, Screen_Page, Screen_Login, Screen_Link, Screen_Test, Screen_Icons, Screen_Log, Screen_Update } Screen;

typedef enum { Do_Toggle, Do_Login, Do_Logout, Do_Start, Do_SendNew, Do_SendAll, Do_Link, Do_Language, Do_Test, Do_Log, Do_Update } Action;
typedef struct { Action act; int set; } Todo;       // what a row does

#define ROWS 10
typedef struct {
    UiRow rows[ROWS];
    Todo todo[ROWS];
    int n;
    char value[ROWS][48];
} Rows;

static const int SHOW_ORDER[] = { Set_GameName, Set_Icon, Set_Timer, Set_Dock, Set_Playtime, Set_Paused, Set_PausedTime, Set_Screens, Set_HbTag };
#define SHOWS ((int)(sizeof(SHOW_ORDER) / sizeof(*SHOW_ORDER)))

static void add(Rows *r, Action act, const char *label, const char *value, bool lit, const char *help) {
    if (r->n == ROWS) return;
    int i = r->n++;
    if (value) snprintf(r->value[i], sizeof(r->value[i]), "%s", value);
    r->rows[i] = (UiRow){ label, value ? r->value[i] : NULL, lit, help };
    r->todo[i] = (Todo){ act, 0 };
}

static void add_toggle(Rows *r, int set, const char *label, const bool *v) {
    add(r, Do_Toggle, label, tr(v[set] ? T_On : T_Off), v[set], tr_setting_help(set));
    r->todo[r->n - 1].set = set;
}

static void rows_for(Rows *r, Page page, const Health *h, const bool *set, const Library *lib) {
    char s[64];
    r->n = 0;
    switch (page) {
    case Page_Status:
        if (!h->login) add(r, Do_Login, tr(T_Login), NULL, false, tr(T_HelpLogin));
        else if (!h->running) add(r, Do_Start, tr(T_Start), NULL, false, tr(T_HelpStart));
        add_toggle(r, Set_Enabled, tr(T_StatusRow), set);
        add_toggle(r, Set_BatterySaver, tr_setting(Set_BatterySaver), set);
        break;
    case Page_Show:
        for (int i = 0; i < SHOWS; i++) add_toggle(r, SHOW_ORDER[i], tr_setting(SHOW_ORDER[i]), set);
        break;
    case Page_Icons:
        snprintf(s, sizeof(s), tr(T_IconsSent), lib->sent);
        if (!h->webhook) add(r, Do_Link, tr(T_Link), tr(T_LinkMissing), false, tr(T_HelpLink));
        add(r, Do_SendNew, tr(T_SendNew), s, lib->sent > 0, tr(T_HelpSendNew));
        add(r, Do_SendAll, tr(T_SendAll), NULL, false, tr(T_HelpSendAll));
        if (h->webhook) add(r, Do_Link, tr(T_Link), tr(T_LinkSaved), true, tr(T_HelpLink));
        break;
    case Page_Account:
        if (h->login) add(r, Do_Logout, tr(T_Logout), NULL, false, tr(T_HelpLogout));
        else add(r, Do_Login, tr(T_Login), NULL, false, tr(T_HelpLogin));
        add(r, Do_Language, tr(T_Language), tr(T_LanguageName), true, tr(T_HelpLanguage));
        break;
    default:
        add(r, Do_Test, tr(T_Test), NULL, false, tr(T_HelpTest));
        add(r, Do_Log, tr(T_Log), NULL, false, tr(T_HelpLog));
        if (updater_new()) {
            snprintf(s, sizeof(s), tr(T_UpdateTo), updater_new());
            add(r, Do_Update, tr(T_Update), s, true, tr(T_HelpUpdate));
        } else add(r, Do_Update, tr(T_Update), NULL, false, tr(T_HelpUpdate));
        break;
    }
}

typedef struct {
    Screen screen;
    int tile;
    Page page;
    bool in_list;
    int sel;
    char msg[200];
    Tone tone;
    u64 msg_until;               // frame
    u64 frame;
    bool look;                   // check the state again now
} App;

static void say(App *a, Tone tone, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(a->msg, sizeof(a->msg), fmt, ap);
    va_end(ap);
    a->tone = tone;
    a->msg_until = a->frame + 240;
}

static void go(App *a, Screen s) { a->screen = s; a->look = true; }
static void go_page(App *a, Page p) { a->page = p; a->tile = p; a->in_list = false; a->sel = 0; go(a, Screen_Page); }

static bool link_address(char *out, size_t size) {
    u32 ip = 0;
    u8 rnd[8];
    char word[16];
    if (R_FAILED(nifmGetCurrentIpAddress(&ip)) || !ip) return false;
    randomGet(rnd, sizeof(rnd));
    if (!phone_open(rnd, word, sizeof(word))) return false;
    snprintf(out, size, "http://%u.%u.%u.%u:%d/%s", (unsigned)(ip & 255), (unsigned)(ip >> 8 & 255), (unsigned)(ip >> 16 & 255), (unsigned)(ip >> 24), PHONE_PORT, word);
    return true;
}

// The code for the phone, as one byte per square
static int make_code(const char *link, uint8_t *grid, int room) {
    uint8_t code[qrcodegen_BUFFER_LEN_FOR_VERSION(6)], work[qrcodegen_BUFFER_LEN_FOR_VERSION(6)];
    if (!qrcodegen_encodeText(link, work, code, qrcodegen_Ecc_LOW, 1, 6, qrcodegen_Mask_AUTO, true)) return 0;
    const int n = qrcodegen_getSize(code);
    for (int i = 0; n <= room && i < n * n; i++) grid[i] = qrcodegen_getModule(code, i % n, i / n);
    return n <= room ? n : 0;
}

static void draw_scan(bool login, const char *code, const char *link) {
    static uint8_t grid[64 * 64];
    static char last[200];
    static int size;
    if (strcmp(last, link)) { size = make_code(link, grid, 64); snprintf(last, sizeof(last), "%s", link); }
    const UiButton b[] = { { 'B', tr(T_Cancel) }, { 0, NULL } };
    UiScan m = {
        .title = tr(login ? T_LoginTitle : T_LinkTitle), .step = login ? tr(T_LoginStep) : NULL,
        .head = tr(login ? T_LoginHead : T_LinkHead), .text = tr(login ? T_LoginText : T_LinkText),
        .or_text = tr(login ? T_LoginOr : T_LinkOr), .code = code, .wait = tr(login ? T_LoginWait : T_LinkWait),
        .small_code = !login, .qr = grid, .qr_size = size, .buttons = b,
    };
    ui_frame_begin();
    ui_scan(&m);
    ui_frame_end();
}

int main(int argc, char **argv) {
    static Health h;
    static Library lib;
    static Report report;
    static Rows rows;
    static Login login;
    static Settings settings;
    char address[80] = "", why[160];
    App a = { .screen = Screen_Home };

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    hidInitializeTouchScreen();
    socketInitializeDefault();
    curl_global_init(CURL_GLOBAL_DEFAULT);
    web_prepare();
    updater_open(argc ? argv[0] : NULL);
    health_open();
    const bool have_ns = R_SUCCEEDED(nsInitialize()), have_psm = R_SUCCEEDED(psmInitialize());

    const Lang own = console_language();
    settings = settings_read();
    if (settings.lang < 0) settings.lang = own;
    bool *const set = settings.on;
    if (!ui_init(settings.lang == Lang_Ja ? Lang_Ja : Lang_En)) goto done;
    health_look(&h);
    library_load(&lib, true);
    if (!h.login) a.tile = Page_Account;
    const time_t opened = time(NULL);

    // every frame: input, then draw the current screen
    while (appletMainLoop()) {
        int tap;
        u64 down = input(&tap);
        Action act = Do_Toggle;
        bool act_now = false;
        int act_set = 0;

        switch (a.screen) {
        case Screen_Home:
            if (down & HidNpadButton_Plus) goto done;
            if (down & HidNpadButton_AnyRight) a.tile = (a.tile + 1) % Page_Count;
            if (down & HidNpadButton_AnyLeft)  a.tile = (a.tile + Page_Count - 1) % Page_Count;
            if (down & HidNpadButton_Minus) { act_now = true; act_set = Set_Enabled; }
            else if (tap >= Hit_Tile && tap < Hit_Tile + Page_Count) go_page(&a, tap - Hit_Tile);
            else if (down & HidNpadButton_A) go_page(&a, a.tile);
            break;

        case Screen_Page: {
            rows_for(&rows, a.page, &h, set, &lib);
            if (a.sel >= rows.n) a.sel = rows.n - 1;
            bool up = down & HidNpadButton_AnyUp, dn = down & HidNpadButton_AnyDown;
            if (tap >= Hit_List && tap < Hit_List + Page_Count) { go_page(&a, tap - Hit_List); break; }
            if (down & HidNpadButton_B) { go(&a, Screen_Home); break; }
            if (a.in_list) {
                int p = a.page;
                if (dn && p < Page_Count - 1) p++;
                if (up && p > 0) p--;
                if (p != (int)a.page) { go_page(&a, p); a.in_list = true; }
                else if (down & (HidNpadButton_A | HidNpadButton_AnyRight)) a.in_list = false;
            } else {
                if (dn) a.sel = (a.sel + 1) % rows.n;
                if (up) a.sel = (a.sel + rows.n - 1) % rows.n;
                if (down & HidNpadButton_AnyLeft) a.in_list = true;
                else if (down & HidNpadButton_A) act_now = true;
            }
            if (tap >= Hit_Row && tap < Hit_Row + rows.n) { a.in_list = false; a.sel = tap - Hit_Row; act_now = true; }
            if (act_now) { act = rows.todo[a.sel].act; act_set = rows.todo[a.sel].set; }
            break;
        }

        case Screen_Login: {
            char user[64];
            if (down & HidNpadButton_B) go(&a, Screen_Page);
            else switch (login_ask(&login, user, sizeof(user))) {
            case Login_Waiting: break;
            case Login_Ok: {
                const bool hook = h.webhook;
                go_page(&a, hook ? Page_Status : Page_Icons);
                say(&a, Tone_Good, tr(hook ? T_MsgLoginOk : T_MsgLoginNext), user);
                break;
            }
            case Login_Refused: go(&a, Screen_Page); say(&a, Tone_Bad, "%s", tr(T_MsgLoginFail)); break;
            }
            if (a.screen != Screen_Login) memset(&login, 0, sizeof(login));
            break;
        }

        case Screen_Link: {
            PhoneState st = Phone_Wait;
            if (down & HidNpadButton_B) go(&a, Screen_Page);
            else st = phone_poll();
            if (st == Phone_Done) {
                go_page(&a, Page_Icons);
                say(&a, Tone_Good, "%s", tr(T_MsgLinkSaved));
                library_load(&lib, false);
            } else if (st == Phone_Failed) { go(&a, Screen_Page); say(&a, Tone_Bad, "%s", tr(T_MsgLinkFail)); }
            if (a.screen != Screen_Link) phone_close();
            break;
        }

        case Screen_Log:
            if (down & HidNpadButton_Y && !h.running) {
                health_start(why, sizeof(why));
                a.look = true;
            }
            if (down & HidNpadButton_B) go(&a, Screen_Page);
            break;

        case Screen_Test:
            if (down & HidNpadButton_B) { test_end(); go(&a, Screen_Page); }
            break;

        default:
            if (down & HidNpadButton_B) go(&a, Screen_Page);
            break;
        }

        if (act_now) {
            a.look = true;
            switch (act) {
            case Do_Toggle:
                set[act_set] = !set[act_set];
                settings_write(&settings);
                if (act_set == Set_Enabled) say(&a, set[act_set] ? Tone_Good : Tone_Warn, "%s", tr(set[act_set] ? T_MsgOn : T_MsgOff));
                else say(&a, Tone_Good, "%s", tr(T_MsgSaved));
                break;
            case Do_Language:
                settings.lang = ui_lang() == Lang_En ? Lang_Ja : Lang_En;
                ui_set_lang(settings.lang);
                settings_write(&settings);
                a.msg_until = 0;
                break;
            case Do_Logout:
                account_forget();
                say(&a, Tone_Normal, "%s", tr(T_MsgLoggedOut));
                break;
            case Do_Login:
                why[0] = 0;
                if (!h.internet) say(&a, Tone_Bad, "%s", tr(T_MsgNoWifi));
                else if (!login_begin(&login, why, sizeof(why))) say(&a, Tone_Bad, "%s (%s)", tr(T_MsgLoginFail), why);
                else go(&a, Screen_Login);
                break;
            case Do_Start:
                if (health_start(why, sizeof(why))) say(&a, Tone_Good, "%s", tr(T_MsgStarted));
                else say(&a, Tone_Bad, "%s (%s)", tr(T_MsgStartFail), why);
                break;
            case Do_Link:
                if (!h.internet) say(&a, Tone_Bad, "%s", tr(T_MsgNoWifi));
                else if (!link_address(address, sizeof(address))) say(&a, Tone_Bad, "%s", tr(T_MsgLinkFail));
                else go(&a, Screen_Link);
                break;
            case Do_SendNew:
            case Do_SendAll:
                go(&a, Screen_Icons);
                send_icons(&report, act == Do_SendAll);
                library_load(&lib, false);
                break;
            case Do_Test: go(&a, Screen_Test); report_clear(&report, test_working); test_begin(&report); break;
            case Do_Log:  go(&a, Screen_Log); break;
            case Do_Update:
                go(&a, Screen_Update);
                report_clear(&report, update_working);
                updater_run(&report);
                break;
            }
        }

        // the state of the module and the login, every 2 seconds
        if (a.look || a.frame % 120 == 0) {
            health_look(&h);
            if (a.screen == Screen_Log) health_report(&h, &report);
            a.look = false;
        }
        lib.game.docked = appletGetOperationMode() == AppletOperationMode_Console;
        lib.game.elapsed = (int)(time(NULL) - opened);
        const char *msg = a.frame < a.msg_until ? a.msg : NULL;

        switch (a.screen) {
        case Screen_Home: {
            const UiButton b[] = { { '-', tr(set[Set_Enabled] ? T_TurnOff : T_TurnOn) }, { '+', tr(T_Close) }, { 'A', tr(T_OK) }, { 0, NULL } };
            char shows[48], sent[48], fresh[48], clock[32];
            int on = 0;
            for (int i = 0; i < SHOWS; i++) on += set[SHOW_ORDER[i]];
            snprintf(shows, sizeof(shows), tr(T_OnOf), on, SHOWS);
            snprintf(sent, sizeof(sent), tr(T_IconsSent), lib.sent);
            snprintf(fresh, sizeof(fresh), tr(T_NewVersion), updater_new() ? updater_new() : "");
            const bool newer = updater_new() != NULL;
            UiHome m = { .sel = a.tile, .mark = !h.login ? Page_Account : !h.webhook ? Page_Icons : newer ? Page_Help : -1,
                         .game = lib.game, .msg = msg, .tone = a.tone, .buttons = b };
            m.under[Page_Status] = !h.login ? tr(T_NoLogin) : tr(set[Set_Enabled] ? T_On : T_Off);
            m.under[Page_Show] = shows;
            m.under[Page_Icons] = h.webhook ? sent : tr(T_NoLink);
            m.under[Page_Account] = h.login ? h.user : tr(T_NoLogin);
            m.under[Page_Help] = newer ? fresh : NULL;
            if (!h.login) { m.lead = tr(T_StartHere); m.line = tr(T_StartHereHow); }
            time_t now = time(NULL);
            struct tm *lt = localtime(&now);
            u32 battery = 0;
            int n = lt ? snprintf(clock, sizeof(clock), "%d:%02d", lt->tm_hour, lt->tm_min) : 0;
            clock[n] = 0;
            if (have_psm && R_SUCCEEDED(psmGetBatteryChargePercentage(&battery))) snprintf(clock + n, sizeof(clock) - n, "   %u%%", (unsigned)battery);
            m.clock = clock;
            if (!ui_frame_begin()) goto done;
            ui_home(&m);
            ui_frame_end();
            break;
        }
        case Screen_Page: {
            const UiButton b[] = { { 'B', tr(T_Back) }, { 'A', tr(T_OK) }, { 0, NULL } };
            if (a.page == Page_Icons) library_step(&lib);
            rows_for(&rows, a.page, &h, set, &lib);
            if (a.sel >= rows.n) a.sel = rows.n - 1;
            bool bad = !strcmp(h.state, "error");
            TextId st = !h.login ? T_NoLogin : !h.internet ? T_NoInternet : !h.running ? T_NotRunning : bad ? T_Unsure : T_Connected;
            UiPage m = { .page = a.page, .in_list = a.in_list, .sel = a.sel, .rows = rows.rows, .n = rows.n,
                         .state = tr(st), .state_tone = st == T_Connected ? Tone_Normal : Tone_Warn,
                         .game = lib.game, .set = set, .user = h.login ? (h.user[0] ? h.user : "?") : NULL,
                         .strip = lib.strips, .strip_more = lib.sent - lib.strips, .msg = msg, .tone = a.tone, .buttons = b };
            if (a.page == Page_Status) m.note = tr(h.login && !h.running ? T_NotRunning : T_StatusNote);
            if (a.page == Page_Help) m.note = tr(T_StatusNotShowing);
            if (!ui_frame_begin()) goto done;
            ui_page(&m);
            ui_frame_end();
            break;
        }
        case Screen_Login: draw_scan(true, login.code, login.link); break;
        case Screen_Link:  draw_scan(false, address + strlen("http://"), address); break;
        default: {
            const UiButton b[] = { { 'Y', tr(T_Start) }, { 'B', tr(T_Back) }, { 0, NULL } };
            const TextId title = a.screen == Screen_Test ? T_TestTitle : a.screen == Screen_Icons ? T_IconsTitle : a.screen == Screen_Log ? T_LogTitle : T_UpdateTitle;
            draw_report(title, &report, a.screen != Screen_Log, a.screen == Screen_Log && !h.running ? b : b + 1);
            break;
        }
        }
        a.frame++;
    }

done:
    phone_close();
    test_end();
    updater_close();
    ui_exit();
    if (have_psm) psmExit();
    if (have_ns) nsExit();
    health_close();
    curl_global_cleanup();
    socketExit();
    return 0;
}
