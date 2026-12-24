// How an update stays safe:
//   1. every file goes to its own folder first, and its checksum is compared with the release's SHA256SUMS
//   2. only when all are right, the old ones are renamed and the new ones take their place
//   3. if one of them can't be moved, the old ones get their names back

#include "updater.h"

#include <ctype.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include "config.h"
#include "web.h"

#ifdef __SWITCH__
#include <switch.h>
#include "health.h"
typedef Sha256Context Sum;
static void sum_start(Sum *s) { sha256ContextCreate(s); }
static void sum_add(Sum *s, const void *p, size_t n) { sha256ContextUpdate(s, p, n); }
static void sum_end(Sum *s, uint8_t out[32]) { sha256ContextGetHash(s, out); }
#else                                        // the tests on a PC
#include "updater_pc.h"
#endif

#ifndef RELEASE_URL
#define RELEASE_URL "https://api.github.com/repos/" GITHUB_REPO "/releases/latest"
#define RELEASE_FILES "https://github.com/" GITHUB_REPO "/releases/download/"
#endif
#define STAGE GO_DIR "/update"

typedef struct { const char *name; char place[300]; } Part;
static Part parts[] = {
    { "exefs.nsp", "sdmc:/atmosphere/contents/420000000000D0CD/exefs.nsp" },
    { "dockview-go.ovl", "sdmc:/switch/.overlays/dockview-go.ovl" },
    { "dockview-go.nro", "sdmc:/switch/dockview-go.nro" },
};
#define PARTS ((int)(sizeof(parts) / sizeof(*parts)))

typedef struct {
    char tag[24];
    char sums[300], file[PARTS][300];        // where to get them
} Release;

static char found[24];                       // written by the thread before `ready`
static volatile bool ready;

// --- getting things ----------------------------------------------------------------------------

typedef struct { FILE *file; char *text; size_t len, most; Sum sum; } Sink;

static size_t sink_take(char *part, size_t size, size_t n, void *arg) {
    Sink *s = arg;
    n *= size;
    if (s->len + n > s->most) return 0;
    if (s->file) {
        if (fwrite(part, 1, n, s->file) != n) return 0;
        sum_add(&s->sum, part, n);
    } else {
        char *bigger = realloc(s->text, s->len + n + 1);
        if (!bigger) return 0;
        s->text = bigger;
        memcpy(s->text + s->len, part, n);
        s->text[s->len + n] = 0;
    }
    s->len += n;
    return n;
}

// Returns the HTTP code; 0 = no connection, or more than the sink takes.
static long fetch(const char *url, Sink *s, long seconds) {
    CURL *c = web_open(url);
    long http = 0;
    if (!c) return 0;
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);          // GitHub keeps the files on another address
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 4L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, seconds);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, sink_take);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, s);
    if (curl_easy_perform(c) == CURLE_OK) curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &http);
    curl_easy_cleanup(c);
    return http;
}

// --- which version ----------------------------------------------------------------------------------

// "v0.10.2" is newer than "0.9"
static bool newer(const char *a, const char *b) {
    for (int i = 0; i < 3; i++) {
        while (*a && !isdigit((unsigned char)*a)) a++;
        while (*b && !isdigit((unsigned char)*b)) b++;
        char *ea, *eb;
        const long x = strtol(a, &ea, 10), y = strtol(b, &eb, 10);
        if (x != y) return x > y;
        a = ea;
        b = eb;
    }
    return false;
}

// Returns the HTTP code. rel->tag stays empty when the release is not complete.
static long look(Release *rel) {
    memset(rel, 0, sizeof(*rel));
    Sink s = { .most = 512 * 1024 };
    const long http = fetch(RELEASE_URL, &s, 20);
    json_object *o = http == 200 && s.text ? json_tokener_parse(s.text) : NULL, *v, *all;
    free(s.text);
    if (json_object_is_type(o, json_type_object) && json_object_object_get_ex(o, "assets", &all) && json_object_is_type(all, json_type_array)) {
        int have = 0;
        for (size_t i = 0; i < json_object_array_length(all); i++) {
            json_object *a = json_object_array_get_idx(all, i), *n, *u;
            if (!json_object_is_type(a, json_type_object) || !json_object_object_get_ex(a, "name", &n) || !json_object_object_get_ex(a, "browser_download_url", &u)) continue;
            const char *name = json_object_get_string(n), *url = json_object_get_string(u);
            if (!name || !url || strncmp(url, RELEASE_FILES, strlen(RELEASE_FILES)) || strlen(url) >= sizeof(rel->sums)) continue;
            char *to = strcmp(name, "SHA256SUMS") ? NULL : rel->sums;
            for (int p = 0; p < PARTS; p++) if (!strcmp(name, parts[p].name)) to = rel->file[p];
            if (to && !to[0]) { strcpy(to, url); have++; }
        }
        if (have == PARTS + 1 && json_object_object_get_ex(o, "tag_name", &v)) snprintf(rel->tag, sizeof(rel->tag), "%s", json_object_get_string(v));
    }
    if (o) json_object_put(o);
    return http;
}

// --- installing ----------------------------------------------------------------------------------------

static const char *stage_path(int p) {
    static char path[120];
    snprintf(path, sizeof(path), "%s/%s", STAGE, parts[p].name);
    return path;
}
static const char *old_path(int p) {
    static char path[320];
    snprintf(path, sizeof(path), "%s.old", parts[p].place);
    return path;
}

static void stage_clear(void) {
    for (int p = 0; p < PARTS; p++) remove(stage_path(p));
    rmdir(STAGE);
}

// The checksum for a file: "<64 digits> *<name>" on a line of its own
static bool listed(const char *sums, const char *name, char out[65]) {
    for (const char *row = sums; row && *row; row = strchr(row, '\n') ? strchr(row, '\n') + 1 : NULL) {
        const size_t digits = strspn(row, "0123456789abcdef"), n = strlen(name);
        if (digits != 64 || row[64] != ' ') continue;
        const char *is = row + 65 + (row[65] == '*' || row[65] == ' ');
        if (strncmp(is, name, n) || !(is[n] == '\n' || is[n] == '\r' || !is[n])) continue;
        memcpy(out, row, 64);
        out[64] = 0;
        return true;
    }
    return false;
}

static bool get_part(const Release *rel, int p, const char *sums) {
    char want[65], is[65];
    if (!listed(sums, parts[p].name, want)) return false;
    Sink s = { .file = fopen(stage_path(p), "wb"), .most = 64 * 1024 * 1024 };
    if (!s.file) return false;
    sum_start(&s.sum);
    const long http = fetch(rel->file[p], &s, 300);
    const bool written = fclose(s.file) == 0;
    uint8_t raw[32];
    sum_end(&s.sum, raw);
    for (int i = 0; i < 32; i++) snprintf(is + 2 * i, 3, "%02x", raw[i]);
    return http == 200 && written && s.len > 0 && !strcmp(want, is);
}

static bool there(const char *path) { struct stat st; return !stat(path, &st); }

static bool swap_all(void) {
    int done = 0;
    for (; done < PARTS; done++) {
        remove(old_path(done));
        const bool had = there(parts[done].place);
        if (had && rename(parts[done].place, old_path(done))) break;
        if (rename(stage_path(done), parts[done].place)) {
            if (had) rename(old_path(done), parts[done].place);
            break;
        }
    }
    const bool ok = done == PARTS;
    while (!ok && done-- > 0) {
        if (!there(old_path(done))) continue;               // it was not there before; the new one does no harm
        remove(parts[done].place);
        rename(old_path(done), parts[done].place);
    }
    for (int p = 0; ok && p < PARTS; p++) remove(old_path(p));
    return ok;
}

void updater_run(Report *r) {
    Release rel;
    report_say(r, Tone_Normal, "Looking for a new version...");
    const long http = look(&rel);
    if (http == 404) { report_say(r, Tone_Normal, "There is no version on GitHub yet."); return; }
    if (http != 200) { report_say(r, Tone_Bad, http ? "GitHub answered with an error (HTTP %ld). Try again later." : "No connection to GitHub.", http); return; }
    if (!rel.tag[0]) { report_say(r, Tone_Bad, "The newest version is not complete yet. Try again later."); return; }
    if (!newer(rel.tag, GO_VERSION)) { report_say(r, Tone_Good, "You have the newest version, %s.", GO_VERSION); return; }

    report_say(r, Tone_Normal, "Getting %s...", rel.tag);
    mkdir(STAGE, 0777);
    Sink sums = { .most = 16 * 1024 };
    bool ok = fetch(rel.sums, &sums, 30) == 200 && sums.text;
    r->total = PARTS;
    for (int p = 0; ok && p < PARTS; p++) {
        r->done = p;
        ok = get_part(&rel, p, sums.text);
        r->done = p + ok;
        report_say(r, ok ? Tone_Normal : Tone_Bad, ok ? "%s is here and complete." : "%s did not arrive in one piece.", parts[p].name);
    }
    free(sums.text);
    if (ok) {
        ok = swap_all();
        if (!ok) report_say(r, Tone_Bad, "The files can't be replaced right now.");
    }
    stage_clear();
    if (!ok) { report_say(r, Tone_Warn, "Nothing was changed. You still have %s.", GO_VERSION); return; }
    ready = false;
    if (health_restart()) report_say(r, Tone_Good, "Done. Close this app and open it again to use %s.", rel.tag);
    else report_say(r, Tone_Good, "Done. Restart the console to use %s.", rel.tag);
}

// --- the look in the background ----------------------------------------------------------------------------

static void background(void *unused) {
    (void)unused;
    Release rel;
    if (look(&rel) == 200 && rel.tag[0] && newer(rel.tag, GO_VERSION)) {
        snprintf(found, sizeof(found), "%s", rel.tag);
        __sync_synchronize();
        ready = true;
    }
}

const char *updater_new(void) { return ready ? found : NULL; }

#ifdef __SWITCH__
static Thread thread;
static bool started;

void updater_open(const char *own_path) {
    // started from another place, like switch/dockview-go/dockview-go.nro
    if (own_path && !strncmp(own_path, "sdmc:/", 6) && strlen(own_path) < sizeof(parts[0].place) - 8) strcpy(parts[PARTS - 1].place, own_path);
    started = R_SUCCEEDED(threadCreate(&thread, background, NULL, NULL, 0x10000, 0x3B, -2)) && R_SUCCEEDED(threadStart(&thread));
}

void updater_close(void) {
    if (!started) return;
    threadWaitForExit(&thread);
    threadClose(&thread);
    started = false;
}
#endif
