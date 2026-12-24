#include "health.h"

#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <switch.h>
#include "account.h"
#include "config.h"
#include "web.h"

#define MODULE_PLACE "sdmc:/atmosphere/contents/420000000000D0CD"
#define FRESH_SECONDS 150            // the module writes at least once a minute

static bool have_net, have_pm;
static char versions[80];

void health_open(void) {
    have_net = R_SUCCEEDED(nifmInitialize(NifmServiceType_User));
    have_pm = R_SUCCEEDED(pmdmntInitialize());
    SetSysFirmwareVersion fw = {0};
    if (R_SUCCEEDED(setsysInitialize())) { setsysGetFirmwareVersion(&fw); setsysExit(); }
    u64 ams = 0;
    if (R_SUCCEEDED(splInitialize())) { splGetConfig((SplConfigItem)65000, &ams); splExit(); }     // Atmosphere's own number
    snprintf(versions, sizeof(versions), "DockView Go %s, console %s, Atmosphere %d.%d.%d", GO_VERSION, fw.display_version[0] ? fw.display_version : "?",
             (int)(ams >> 56 & 255), (int)(ams >> 48 & 255), (int)(ams >> 40 & 255));
}

void health_close(void) {
    if (have_pm) pmdmntExit();
    if (have_net) nifmExit();
}

static bool runs(u64 program) {
    u64 pid;
    return have_pm && R_SUCCEEDED(pmdmntGetProcessId(&pid, program));
}

// time, state, text, icon, clock difference: one per line
static void read_module(Health *h) {
    char row[5][256] = {{0}};
    FILE *f = fopen(STATUS_PATH, "r");
    for (int i = 0; f && i < 5 && fgets(row[i], sizeof(row[i]), f); i++) row[i][strcspn(row[i], "\r\n")] = 0;
    if (f) fclose(f);
    const long long age = (long long)time(NULL) - atoll(row[0]);
    h->fresh = row[0][0] && age <= FRESH_SECONDS;
    snprintf(h->state, sizeof(h->state), "%.15s", row[1]);
    snprintf(h->doing, sizeof(h->doing), "%.159s", row[2]);
    h->clock_off = (int)(atoll(row[4]) / 60);
}

void health_look(Health *h) {
    struct stat st;
    Hook hook;
    memset(h, 0, sizeof(*h));
    read_module(h);
    h->installed = !stat(MODULE_PLACE "/exefs.nsp", &st) && st.st_size > 0;
    h->at_boot = !stat(MODULE_PLACE "/flags/boot2.flag", &st);
    h->running = have_pm ? runs(SYSMODULE_TID) : h->fresh;
    h->twice = runs(OTHER_TID);
    h->webhook = hook_load(&hook);
    memset(&hook, 0, sizeof(hook));
    h->login = account_there();
    account_name(h->user, sizeof(h->user));
    NifmInternetConnectionType kind;
    NifmInternetConnectionStatus net = 0;
    u32 bars;
    h->internet = have_net && R_SUCCEEDED(nifmGetInternetConnectionStatus(&kind, &bars, &net)) && net == NifmInternetConnectionStatus_Connected;
}

static Result launch(void) {
    const NcmProgramLocation where = { .program_id = SYSMODULE_TID, .storageID = NcmStorageId_None };
    u64 pid;
    return pmshellLaunchProgram(0, &where, &pid);
}

bool health_start(char *why, size_t size) {
    why[0] = 0;
    if (runs(SYSMODULE_TID)) return true;
    Result rc = pmshellInitialize();
    if (R_SUCCEEDED(rc)) { rc = launch(); pmshellExit(); }
    if (R_FAILED(rc)) snprintf(why, size, "%04d-%04d", 2000 + R_MODULE(rc), R_DESCRIPTION(rc));
    return R_SUCCEEDED(rc);
}

bool health_restart(void) {
    if (R_FAILED(pmshellInitialize())) return false;
    if (runs(SYSMODULE_TID)) pmshellTerminateProgram(SYSMODULE_TID);
    for (int i = 0; i < 40 && runs(SYSMODULE_TID); i++) svcSleepThread(50000000);
    const Result rc = launch();
    pmshellExit();
    return R_SUCCEEDED(rc);
}

// --- the page ------------------------------------------------------------------------------------

static void check(Report *r, bool ok, const char *good, const char *bad) {
    report_say(r, ok ? Tone_Good : Tone_Bad, "%s", ok ? good : bad);
    r->line[r->n - 1].dot = true;
}

// The end of the module's log, newest first, so the reason for a problem is never cut off.
static void report_log(Report *r) {
    static char end[6 * 1024 + 1];
    FILE *f = fopen(LOG_PATH, "r");
    if (!f) { report_say(r, Tone_Normal, "The module has not written anything yet."); return; }
    fseek(f, 0, SEEK_END);
    const long size = ftell(f), from = size > (long)sizeof(end) - 1 ? size - (long)sizeof(end) + 1 : 0;
    fseek(f, from, SEEK_SET);
    size_t n = fread(end, 1, sizeof(end) - 1, f);
    fclose(f);
    end[n] = 0;
    char *stop = from ? strchr(end, '\n') : NULL;                 // the first line may be half of one
    stop = stop ? stop + 1 : end;
    char *row;
    for (char *at = end + n; at > stop && r->n < UI_LINES; at = row) {
        if (at[-1] == '\n') *--at = 0;
        for (row = at; row > stop && row[-1] != '\n'; row--) {}
        if (*row) report_say(r, Tone_Normal, "%.*s", UI_TEXT - 1, row);
    }
}

void health_report(const Health *h, Report *r) {
    report_clear(r, NULL);
    report_say(r, Tone_Info, "%s", versions);
    check(r, h->installed, "The background part is on the SD card", "The background part is missing: copy the atmosphere folder to the SD card again");
    if (h->installed && !h->at_boot) check(r, false, "", "It does not start with the console. Did you turn it off in ovl-sysmodules?");
    check(r, h->running, "It is running", "It is not running: press Y to start it");
    check(r, h->login, "Logged in to Discord", "Not logged in: open Account");
    check(r, h->internet, "Internet", "No internet");
    check(r, h->webhook, "Webhook link for the icons", "No webhook link, so no icons: open Icons");
    if (h->twice) check(r, false, "", "Another Discord module is running too, so your game shows twice");
    if (h->clock_off) report_say(r, Tone_Warn, "The console's clock is %d min %s. That is corrected for Discord.", abs(h->clock_off), h->clock_off < 0 ? "fast" : "slow");
    if (h->doing[0]) report_say(r, !strcmp(h->state, "error") ? Tone_Bad : !strcmp(h->state, "live") ? Tone_Good : Tone_Normal, "Now: %s%s", !strcmp(h->state, "live") ? "on Discord: " : "", h->doing);
    report_say(r, Tone_Info, "What happened last, newest first:");
    report_log(r);
}
