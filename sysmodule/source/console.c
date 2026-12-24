#include "console.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <switch.h>
#include "journal.h"
#include "title_name.h"
#include "web.h"

static bool have_diary, have_loader;
static int language = -1;

void console_open(void) {
    u64 raw = 0;
    char code[9] = "";
    pmdmntInitialize();
    nsInitialize();
    apmInitialize();
    psmInitialize();
    have_diary = R_SUCCEEDED(pdmqryInitialize());
    have_loader = R_SUCCEEDED(ldrDmntInitialize());
    if (R_SUCCEEDED(setInitialize())) { setGetSystemLanguage(&raw); setExit(); }
    memcpy(code, &raw, 8);
    language = name_place(code);
    if (!have_diary) note("The console's play log can't be read, so the HOME Menu looks like the game");
}

// --- games ------------------------------------------------------------------------------------------

// Name and icon of a title. Large, so only for a moment; the caller frees it.
static NsApplicationControlData *control(u64 id, size_t *icon) {
    NsApplicationControlData *c = malloc(sizeof(*c));
    u64 size = 0;
    if (c && R_SUCCEEDED(nsGetApplicationControlData(NsApplicationControlSource_Storage, id, c, sizeof(*c), &size)) && size >= sizeof(c->nacp) && size <= sizeof(*c)) {
        *icon = size - sizeof(c->nacp);
        return c;
    }
    free(c);
    return NULL;
}

// A collection can run its parts under ids of their own; the last three digits are 0 in the one that has the name.
static u64 game_now(const char **name) {
    static u64 last, game, nameless;
    static int tries;
    static char title[129];
    u64 pid, program = 0;
    *name = title;
    if (R_FAILED(pmdmntGetApplicationProcessId(&pid)) || R_FAILED(pmdmntGetProgramId(&program, pid)) || !program) return 0;
    if (program == last) return game;
    size_t icon;
    game = program;
    NsApplicationControlData *c = control(program, &icon);
    if (!c && (program & 0xFFF)) {
        c = control(program & ~0xFFFULL, &icon);
        if (c) game = program & ~0xFFFULL;
    }
    if (!c || !title_name(&c->nacp, language, title, sizeof(title))) {
        snprintf(title, sizeof(title), "%016lX", game);
        tries = nameless == program ? tries + 1 : 0;
        nameless = program;
        if (!c && tries < 5) return game;              // too early perhaps: look again next time
    }
    free(c);
    last = program;
    note("Game: %s (%016lX)", title, game);
    return game;
}

long long console_minutes(uint64_t game) {
    PdmPlayStatistics s;
    if (!have_diary || !game || R_FAILED(pdmqryQueryPlayStatisticsByApplicationId(game, false, &s))) return 0;
    return (long long)(s.playtime / 60000000000ULL);
}

// --- what is in front -----------------------------------------------------------------------------------

static Place place_of(u8 applet) {
    switch (applet) {
    case AppletId_application:              return On_Game;
    case AppletId_OverlayApplet:            return On_Overlay;
    case AppletId_SystemAppletMenu:         return On_Home;
    case AppletId_LibraryAppletShop:        return On_Shop;
    case AppletId_LibraryAppletMyPage:      return On_User;
    case AppletId_LibraryAppletWeb:
    case AppletId_LibraryAppletOfflineWeb:  return On_Web;
    case AppletId_LibraryAppletMiiEdit:     return On_Mii;
    case AppletId_LibraryAppletPhotoViewer: return On_Album;
    default:                                return On_Dialog;
    }
}

#define DIARY 64
static Place in_front(u64 game) {
    static PdmPlayEvent page[DIARY];
    static Move move[DIARY];
    s32 all, first = 0, last = 0, n = 0;
    int moves = 0;
    if (!have_diary || R_FAILED(pdmqryGetAvailablePlayEventRange(&all, &first, &last)) || all <= 0) return game ? On_Game : On_Home;
    const s32 from = last - first >= DIARY ? last - DIARY + 1 : first;
    if (R_FAILED(pdmqryQueryPlayEvent(from, page, DIARY, &n))) return game ? On_Game : On_Home;
    for (s32 i = 0; i < n; i++) {
        if (page[i].play_event_type != PdmPlayEventType_Applet) continue;
        const u32 *id = page[i].event_data.applet.program_id;      // the high half comes first
        const u8 applet = page[i].event_data.applet.applet_id;
        move[moves++] = (Move){ place_of(applet), applet, page[i].event_data.applet.event_type == PdmAppletEventType_InFocus, (u64)id[0] << 32 | id[1] };
    }
    return place_now(move, moves, game);
}

// The Homebrew Menu takes the place of the album. It is one single program file; Nintendo's album has several.
static bool album_open(bool *homebrew) {
    static u64 last;
    static bool was;
    u64 pid;
    if (R_FAILED(pmdmntGetProcessId(&pid, ALBUM_ID))) return false;
    if (pid != last) {
        LoaderModuleInfo parts[8];
        s32 n = 1;
        if (have_loader && R_FAILED(ldrDmntGetProcessModuleInfo(pid, parts, 8, &n))) n = 1;
        was = n < 2;
        last = pid;
    }
    *homebrew = was;
    return true;
}

Seen console_look(void) {
    Seen s = {0};
    ApmPerformanceMode mode;
    s.game = game_now(&s.name);
    const bool album = album_open(&s.homebrew);
    s.place = album ? On_Album : in_front(s.game);
    s.docked = R_SUCCEEDED(apmGetPerformanceMode(&mode)) && mode == ApmPerformanceMode_Boost;
    return s;
}

bool console_online(void) {
    NifmInternetConnectionType kind;
    NifmInternetConnectionStatus is = 0;
    u32 bars;
    return R_SUCCEEDED(nifmGetInternetConnectionStatus(&kind, &bars, &is)) && is == NifmInternetConnectionStatus_Connected;
}

bool console_on_battery(void) {
    PsmChargerType plug;
    return R_SUCCEEDED(psmGetChargerType(&plug)) && plug == PsmChargerType_Unconnected;
}

// --- icons ---------------------------------------------------------------------------------------------------

#define HOMEBREW_ICON "https://raw.githubusercontent.com/switchbrew/nx-hbmenu/master/icon.jpg"
#define TRY_AGAIN 600

static IconState icon_do(uint64_t game, char *url, size_t size, bool send) {
    static u64 last, failed;                     // the one it is about, so the file is not read on every press of HOME
    static char last_url[200];
    static long long failed_at;
    Hook hook;
    size_t len = 0;
    IconState is = Icon_None;
    url[0] = 0;
    if (game == ALBUM_ID) { snprintf(url, size, HOMEBREW_ICON); return Icon_Ready; }
    if (!game || !hook_load(&hook)) { last = 0; return Icon_None; }
    if (game == last) { snprintf(url, size, "%s", last_url); return Icon_Ready; }
    if (game == failed && clock_now() - failed_at < TRY_AGAIN) return Icon_None;

    NsApplicationControlData *c = control(game, &len);
    if (c && len) {
        u8 sum[SHA256_HASH_SIZE];
        char app[17], print[17], picture[96], why[120];
        sha256CalculateHash(sum, c->icon, len);
        for (int i = 0; i < 8; i++) snprintf(print + 2 * i, 3, "%02x", sum[i]);
        snprintf(app, sizeof(app), "%016lx", game);
        if (icon_known(&hook, app, print, url, size)) is = Icon_Ready;
        else if (!send) is = Icon_New;
        else if (icon_send(&hook, c->icon, len, picture, sizeof(picture), why, sizeof(why)) == 200) {
            icon_save(&hook, app, print, picture);
            is = icon_known(&hook, app, print, url, size) ? Icon_Ready : Icon_None;
            note("The icon was sent");
        } else {
            note("The icon was not sent: %s", why);
            failed = game;
            failed_at = clock_now();
        }
    }
    free(c);
    memset(&hook, 0, sizeof(hook));
    if (is == Icon_Ready) { last = game; snprintf(last_url, sizeof(last_url), "%s", url); }
    return is;
}

IconState icon_find(uint64_t game, char *url, size_t size) { return icon_do(game, url, size, false); }
bool icon_send_new(uint64_t game, char *url, size_t size) { return icon_do(game, url, size, true) == Icon_Ready; }
