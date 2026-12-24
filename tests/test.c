// The parts that need no console. tests/run.sh starts it.
static const char *how = "ok";
static const char *at(const char *end);
#define GO_PROTOCOLS (CURLPROTO_HTTP | CURLPROTO_HTTPS)
#define DISCORD_API at("")
#define RELEASE_URL at("/latest")
#define RELEASE_FILES at("/files/")
#include "../app/source/account.c"
#undef MODULE_PLACE
#include "../app/source/updater.c"
#include "settings.h"
#include "title_name.h"

static int wrong;
#define CHECK(x) do { if (!(x)) { printf("WRONG: %s (line %d)\n", #x, __LINE__); wrong++; } } while (0)

static const char *at(const char *end) {
    static char all[4][160];
    static int i;
    char *s = all[i++ & 3];
    snprintf(s, 160, "http://127.0.0.1:%s/%s%s", getenv("FAKE"), how, end);
    return s;
}
static void file(const char *path, const char *text) { CHECK(put(path, text)); }
static bool same(const char *path, const char *text) { char s[64]; get(path, s, sizeof(s)); return !strncmp(s, text, strlen(text)); }
static const char *last(const Report *r) { return r->n ? r->line[r->n - 1].text : ""; }

static void test_settings(void) {
    remove(SETTINGS_PATH);
    Settings s = settings_read();
    CHECK(s.lang == -1 && s.on[Set_Enabled] && !s.on[Set_BatterySaver]);
    s.on[Set_Dock] = false; s.on[Set_BatterySaver] = true; s.lang = 1;
    CHECK(settings_write(&s));
    Settings t = settings_read();
    CHECK(!memcmp(s.on, t.on, sizeof(s.on)) && t.lang == 1);
    file(SETTINGS_PATH, "# note\npaused = 0\r\nunknown=1\nno sign\nlanguage=0");       // written by hand
    t = settings_read();
    CHECK(!t.on[Set_Paused] && t.on[Set_Dock] && t.lang == 0);
}

static void test_names(void) {
    static uint8_t c[0x4000], table[NAMES_PACKED * NAME_ENTRY];
    char out[64];
    CHECK(name_place("ja") == 2 && name_place("zh-CN") == name_place("zh-Hans") && name_place("xx") == -1);
    CHECK(!title_name(c, 0, out, sizeof(out)));
    strcpy((char *)c, "Smash"); strcpy((char *)c + 2 * NAME_ENTRY, "スマブラ");
    CHECK(title_name(c, 2, out, sizeof(out)) && !strcmp(out, "スマブラ"));
    CHECK(title_name(c, 5, out, sizeof(out)) && !strcmp(out, "Smash"));
    CHECK(title_name(c, 2, out, 8) && !strcmp(out, "スマ"));                              // never half a character
    strcpy((char *)c + 2 * NAME_ENTRY, "???");
    CHECK(title_name(c, 2, out, sizeof(out)) && !strcmp(out, "Smash"));
    memcpy(c + 2 * NAME_ENTRY, "\xE3\x82", 3);
    CHECK(title_name(c, 2, out, sizeof(out)) && !strcmp(out, "Smash"));
    strcpy((char *)table + 17 * NAME_ENTRY, "Thai one"); strcpy((char *)table, "Packed");
    memset(c, 0, sizeof(c));
    z_stream z = {0};
    deflateInit2(&z, 9, Z_DEFLATED, -15, 8, 0);
    z.next_in = table; z.avail_in = sizeof(table); z.next_out = c + 2; z.avail_out = NAME_TABLE - 2;
    CHECK(deflate(&z, Z_FINISH) == Z_STREAM_END);
    c[0] = z.total_out & 255; c[1] = z.total_out >> 8; c[NAME_PACKED_AT] = 1;
    deflateEnd(&z);
    CHECK(title_name(c, 17, out, sizeof(out)) && !strcmp(out, "Thai one"));
    CHECK(title_name(c, 3, out, sizeof(out)) && !strcmp(out, "Packed"));
    memset(c, 0xFF, 0x3000);
    CHECK(!title_name(c, 0, out, sizeof(out)));
}

static LoginResult wait_login(Login *l, char *name, size_t size) {
    LoginResult r;
    while ((r = login_ask(l, name, size)) == Login_Waiting) usleep(50000);
    return r;
}

static void test_account(void) {
    Login l;
    char why[100] = "", name[64] = "";
    static Report r;
    account_forget();
    how = "phish"; CHECK(!login_begin(&l, why, sizeof(why)));
    how = "refuse"; CHECK(login_begin(&l, why, sizeof(why)) && wait_login(&l, name, sizeof(name)) == Login_Refused && !account_there());
    how = "login"; CHECK(login_begin(&l, why, sizeof(why)) && !strcmp(l.code, "ABCD-EFGH"));
    CHECK(login_ask(&l, name, sizeof(name)) == Login_Waiting);
    CHECK(wait_login(&l, name, sizeof(name)) == Login_Ok && !strcmp(name, "Melodi Ünï") && same(TOKEN_PATH, "FIRST") && same(USER_PATH, "Melodi"));
    report_clear(&r, NULL); test_begin(&r);
    CHECK(same(TOKEN_PATH, "NEXT") && test_session[0] && strstr(last(&r), "Activity Privacy"));
    test_end();
    CHECK(!test_session[0] && !test_token[0]);
    report_clear(&r, NULL); test_begin(&r);                                              // the old login is used up
    CHECK(strstr(last(&r), "no longer valid") && !test_session[0]);
    account_forget(); CHECK(!account_there());
    report_clear(&r, NULL); test_begin(&r); CHECK(strstr(last(&r), "not logged in"));
}

static const char *update(const char *way) {
    static Report r;
    how = way;
    report_clear(&r, NULL);
    updater_run(&r);
    struct stat st;
    CHECK(stat(STAGE, &st) != 0);
    return last(&r);
}

static void test_updater(void) {
    CHECK(newer("v0.10.0", "0.9.9") && newer("v1", "0.9") && !newer("v0.1.0", "0.1.0") && !newer("0.1", "0.1.0") && newer("0.1.1", "0.1"));
    for (int p = 0; p < PARTS; p++) file(parts[p].place, "old");
#define OLD() (same(parts[0].place, "old") && same(parts[1].place, "old") && same(parts[2].place, "old"))
    CHECK(strstr(update("none"), "no version") && OLD());
    CHECK(strstr(update("broken"), "not complete") && OLD());
    CHECK(strstr(update("partial"), "not complete") && OLD());
    CHECK(strstr(update("elsewhere"), "not complete") && OLD());
    CHECK(strstr(update("same"), "newest") && OLD());
    CHECK(strstr(update("damaged"), "Nothing was changed") && OLD());
    // the last file can't be replaced: a folder with something in it is in the way
    remove(parts[2].place); mkdir(parts[2].place, 0777); mkdir(old_path(2), 0777);
    char inside[340]; snprintf(inside, sizeof(inside), "%s/x", old_path(2)); file(inside, "x");
    CHECK(strstr(update("ok"), "Nothing was changed") && same(parts[0].place, "old") && same(parts[1].place, "old"));
    remove(inside); rmdir(old_path(2)); rmdir(parts[2].place); file(parts[2].place, "old");
    CHECK(strstr(update("ok"), "Done") && same(parts[0].place, "new module") && same(parts[1].place, "new overlay") && same(parts[2].place, "new app"));
    for (int p = 0; p < PARTS; p++) CHECK(!there(old_path(p)));
    how = "ok"; background(NULL); CHECK(updater_new() && !strcmp(updater_new(), "v0.10.0"));
}

int main(void) {
    curl_global_init(CURL_GLOBAL_DEFAULT);
    test_settings(); test_names(); test_account(); test_updater();
    curl_global_cleanup();
    printf(wrong ? "%d wrong\n" : "all good\n", wrong);
    return wrong != 0;
}
