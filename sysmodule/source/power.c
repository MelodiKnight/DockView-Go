// Sleeping and waking up.
//
// The console asks every module in turn, "ready to sleep?", and waits for the answer. The internet still works at that
// moment, so it is the only chance to change the status. A small thread hears the question and holds the answer back
// until the main thread is done, but never longer than PATIENCE.

#include <switch.h>
#include "console.h"
#include "journal.h"

#define OUR_ID 0x4456
#define PATIENCE 8000000000ULL
#define SECOND 1000000000ULL

static Mutex lock;
static CondVar changed;
static Power news;                               // not yet seen by the main thread
static u32 asked, answered;                      // number of the question, and of the last one that was dealt with
static u32 working_on;

static PscPmModule module;
static Thread ear;

static void listen(void *unused) {
    (void)unused;
    for (;;) {
        PscPmState state;
        u32 flags;
        if (R_FAILED(eventWait(&module.event, UINT64_MAX)) || R_FAILED(pscPmModuleGetRequest(&module, &state, &flags))) { svcSleepThread(SECOND); continue; }
        const bool sleep = state == PscPmState_ReadySleep, off = state == PscPmState_ReadyShutdown;
        mutexLock(&lock);
        if (sleep || off || state == PscPmState_Awake) {
            news = sleep ? Power_Sleep : off ? Power_Off : Power_Awake;
            condvarWakeAll(&changed);
        }
        if (sleep || off) {
            const u32 mine = ++asked;
            const u64 end = armTicksToNs(armGetSystemTick()) + PATIENCE;
            for (u64 now; answered != mine && (now = armTicksToNs(armGetSystemTick())) < end;) condvarWaitTimeout(&changed, &lock, end - now);
        }
        mutexUnlock(&lock);
        pscPmModuleAcknowledge(&module, state);
    }
}

static void open_once(void) {
    static bool tried;
    static const u32 after[] = { PscPmModuleId_Fs, PscPmModuleId_Nifm };       // these must still work when we are asked
    if (tried) return;
    tried = true;
    Result rc = pscmInitialize();
    if (R_SUCCEEDED(rc)) rc = pscmGetPmModule(&module, (PscPmModuleId)OUR_ID, after, 2, true);
    if (R_FAILED(rc)) { note("Sleep can't be noticed (%08X)", rc); return; }
    rc = threadCreate(&ear, listen, NULL, NULL, 0x3000, 0x2B, -2);
    if (R_SUCCEEDED(rc)) rc = threadStart(&ear);
    if (R_FAILED(rc)) {
        // nobody would answer, and the console would never sleep
        pscPmModuleFinalize(&module);
        pscPmModuleClose(&module);
        note("Sleep can't be noticed (%08X)", rc);
    }
}

Power power_wait(int ms) {
    open_once();
    const u64 end = ms < 0 ? UINT64_MAX : armTicksToNs(armGetSystemTick()) + (u64)ms * 1000000;
    mutexLock(&lock);
    for (u64 now; news == Power_Same && (now = armTicksToNs(armGetSystemTick())) < end;) condvarWaitTimeout(&changed, &lock, ms < 0 ? UINT64_MAX : end - now);
    const Power is = news;
    news = Power_Same;
    working_on = asked;
    mutexUnlock(&lock);
    return is;
}

void power_ready(void) {
    mutexLock(&lock);
    answered = working_on;                       // if it took too long, a newer question is not answered by this
    condvarWakeAll(&changed);
    mutexUnlock(&lock);
}
