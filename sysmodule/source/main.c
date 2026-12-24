// The background module of DockView Go: shows on Discord what the console is doing.
//
//   console.c  what is open and in front      card.c     what Discord should show then
//   power.c    sleeping and waking up         discord.c  telling Discord
//   journal.c  the log and the status file
//
// Every two seconds: look, decide, and only if something is different, tell Discord.

#include <string.h>
#include <switch.h>
#include "config.h"
#include "console.h"
#include "discord.h"
#include "journal.h"
#include "web.h"

#define MEMORY (512 * 1024)                      // all there is; modules share very little
#define KEEP_ALIVE (15 * 60)                     // Discord forgets a status after about 20 minutes
#define TRY_AGAIN 30

// --- before main: libnx calls these ----------------------------------------------------------------

u32 __nx_applet_type = AppletType_None;
u32 __nx_fs_num_sessions = 1;
SslServiceType __nx_ssl_service_type = SslServiceType_System;

void __libnx_initheap(void) {
    extern char *fake_heap_start, *fake_heap_end;
    static _Alignas(0x1000) char memory[MEMORY];
    fake_heap_start = memory;
    fake_heap_end = memory + MEMORY;
}

static void must(Result rc) { if (R_FAILED(rc)) diagAbortWithResult(rc); }

void __appInit(void) {
    // sm stays open: looking up an internet address asks it for a new connection each time
    must(smInitialize());
    if (R_SUCCEEDED(setsysInitialize())) {
        SetSysFirmwareVersion v;
        if (R_SUCCEEDED(setsysGetFirmwareVersion(&v))) hosversionSet(MAKEHOSVERSION(v.major, v.minor, v.micro));
        setsysExit();
    }
    must(fsInitialize());
    must(fsdevMountSdmc());
    timeInitialize();
    nifmInitialize(NifmServiceType_System);
}

void __appExit(void) {
    fsdevUnmountAll();
    fsExit();
    smExit();
}

void wait_ms(int ms) { svcSleepThread((s64)ms * 1000000); }

// --- telling Discord ------------------------------------------------------------------------------------

static Settings settings;
static Choice choice;
static bool sent, offline;                       // did the last one arrive? was there no internet?
static bool tidy = true;                         // there may be old statuses on Discord
static long long sent_at;

static void tell(const Card *card, bool again) {
    char tail[40] = "", icon[200] = "";
    sent_at = clock_now();
    offline = !console_online();
    if (offline) {
        sent = false;
        status_say("error", "No internet. Waiting for it.");
        return;
    }
    if (card->hidden) {
        if (!discord_clear()) tidy = true;       // later then
        sent = true;
        status_icon[0] = 0;
        status_say(settings.on[Set_Enabled] ? "idle" : "off", card->note);
        return;
    }
    if (card->total) card_total(tail, sizeof(tail), console_minutes(card->game));
    const bool fresh = card->icon && icon_find(card->game, icon, sizeof(icon)) == Icon_New;
    sent = again ? discord_keep(card, tail, icon) : discord_show(card, tail, icon);
    // a game that was never shown: its name first, and the icon when it has arrived
    if (sent && fresh && icon_send_new(card->game, icon, sizeof(icon))) sent = discord_show(card, tail, icon);
    snprintf(status_icon, sizeof(status_icon), "%s", icon);
    if (sent) note("On Discord: %s, %s%s", card->name, card->line, tail);
    status_say(sent ? "live" : "error", sent ? card->note : discord_why);
}

// --- settings ------------------------------------------------------------------------------------------------

// Taken when it was the same twice: the app may be writing the file right now
static bool settings_changed(void) {
    static Settings before;
    const Settings now = settings_read();
    const bool steady = !memcmp(now.on, before.on, sizeof(now.on)), new = memcmp(now.on, settings.on, sizeof(now.on)) != 0;
    before = now;
    if (!steady || !new) return false;
    settings = now;
    return true;
}

// --- one look ---------------------------------------------------------------------------------------------------

static Playtime playtime;
static bool logged_in;
static long long tidy_at;

static void look(void) {
    const bool was = logged_in;
    logged_in = discord_logged_in();
    if (was && !logged_in) { discord_logout(); choice.any = false; }
    if (!was && logged_in) { choice.any = false; tidy = true; tidy_at = 0; }
    if (settings_changed()) { note("The settings are different now"); choice.any = false; }

    const long long now = clock_now();
    const Seen seen = console_look();
    playtime_look(&playtime, &seen, now);
    if (!logged_in) { status_icon[0] = 0; status_say("login", "Not logged in. Open DockView Go and log in."); return; }
    if (tidy && (now >= tidy_at || now < tidy_at - TRY_AGAIN) && console_online()) { tidy = !discord_tidy(); tidy_at = now + TRY_AGAIN; }

    const Card card = card_make(&seen, &playtime, &settings, now);
    const long long age = now - sent_at;
    if (choice_take(&choice, &card)) tell(&choice.shown, false);
    else if (!choice.any) return;
    else if (!sent && (age >= TRY_AGAIN || age < 0 || (offline && console_online()))) tell(&card, false);
    else if (sent && !choice.shown.hidden && (age >= KEEP_ALIVE || age < 0)) tell(&card, true);
}

// The internet is still there, but only for some seconds
static void before_sleep(bool off) {
    playtime_pause(&playtime, clock_now());
    const bool pause = !off && choice.any && choice.shown.game && !choice.shown.hidden && settings.on[Set_Paused] && !settings.on[Set_BatterySaver];
    note(off ? "Switching off" : "Going to sleep");
    if (logged_in && console_online()) {
        discord_hurry(true);
        bool ok = false;
        if (pause) {
            // without a refresh Discord takes it away after about 20 minutes
            Seen asleep = console_look();
            asleep.homebrew = false;
            asleep.place = On_Sleep;
            if (asleep.game) {
                const Card card = card_make(&asleep, &playtime, &settings, clock_now());
                char icon[200] = "";
                if (card.icon) icon_find(card.game, icon, sizeof(icon));
                ok = discord_show(&card, "", icon);
            }
        }
        if (!ok) discord_clear();
        discord_hurry(false);
    }
    status_say("idle", off ? "The console is off" : "The console is asleep");
}

int main(void) {
    // small buffers: four of each come out of our memory
    static const SocketInitConfig net = {
        .tcp_tx_buf_size = 0x1000, .tcp_rx_buf_size = 0x1000, .tcp_tx_buf_max_size = 0x2800, .tcp_rx_buf_max_size = 0x3000,
        .udp_tx_buf_size = 0x800, .udp_rx_buf_size = 0x1000,
        .sb_efficiency = 4, .num_bsd_sessions = 3, .bsd_service_type = BsdServiceType_System,
    };
    bool asleep = false;
    web_prepare();
    journal_start();
    const Result rc = socketInitialize(&net);
    if (R_FAILED(rc)) note("No internet for this module (%08X). Too many modules at once?", rc);
    curl_global_init(CURL_GLOBAL_DEFAULT);
    console_open();
    settings = settings_read();
    status_say("idle", "Started");

    for (;;) {
        if (!asleep) { look(); status_alive(); }
        const bool slow = settings.on[Set_BatterySaver] && console_on_battery();
        switch (power_wait(asleep ? -1 : slow ? 5000 : 2000)) {
        case Power_Sleep: before_sleep(false); asleep = true; power_ready(); break;
        case Power_Off:   before_sleep(true);  asleep = true; power_ready(); break;
        case Power_Awake:
            if (asleep) note("Awake again");
            asleep = false;
            choice.any = false;
            tidy = true;
            tidy_at = 0;
            break;
        case Power_Same: break;
        }
    }
}
