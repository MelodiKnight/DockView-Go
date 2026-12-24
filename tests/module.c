// The module's decisions, and its talk with Discord. tests/run.sh starts it, next to the pretend Discord (fake.py).
static const char *how = "ok";
static const char *at(void);
#define GO_PROTOCOLS (CURLPROTO_HTTP | CURLPROTO_HTTPS)
#define DISCORD_API at()
#include <strings.h>
#include "../sysmodule/source/card.c"
#include "../sysmodule/source/discord.c"

static int wrong;
#define CHECK(x) do { if (!(x)) { printf("WRONG: %s (line %d)\n", #x, __LINE__); wrong++; } } while (0)

static long long pretend_now = 1000000;
long long clock_now(void) { return pretend_now; }
void note(const char *t, ...) { (void)t; }
long long status_clock_off;
char status_icon[200];
static int waited;
void wait_ms(int ms) { waited += ms; }

static const char *at(void) {
    static char all[4][160];
    static int i;
    char *s = all[i++ & 3];
    snprintf(s, 160, "http://127.0.0.1:%s/%s", getenv("FAKE"), how);
    return s;
}

#define GAME 0x01006A800016E000ULL
#define FORWARDER 0x0500000000001234ULL

static void test_place(void) {
#define G(id, in) { On_Game, 1, in, id }
#define P(p, in) { p, 10 + p, in, 0 }
#define WHERE(game, ...) ({ const Move m[] = { __VA_ARGS__ }; place_now(m, sizeof(m) / sizeof(*m), game); })
    CHECK(place_now(NULL, 0, 0) == On_Home && place_now(NULL, 0, GAME) == On_Game);
    CHECK(WHERE(GAME, P(On_Home, 1), P(On_Home, 0), G(GAME, 1)) == On_Game);
    CHECK(WHERE(GAME, G(GAME, 1), G(GAME, 0), P(On_Home, 1)) == On_Home);
    CHECK(WHERE(GAME, G(GAME, 1), G(GAME, 0), P(On_Home, 1), P(On_Shop, 1)) == On_Shop);
    CHECK(WHERE(GAME, G(GAME, 1), G(GAME, 0), P(On_Home, 1), P(On_Shop, 1), P(On_Shop, 0)) == On_Home);
    CHECK(WHERE(GAME, G(GAME, 1), P(On_Overlay, 1)) == On_Game);                  // the volume
    CHECK(WHERE(GAME, G(GAME, 1), G(GAME, 0), P(On_Dialog, 1)) == On_Game);       // the keyboard
    CHECK(WHERE(0, P(On_Home, 1), P(On_Dialog, 1)) == On_Home);
    CHECK(WHERE(0, G(GAME, 1)) == On_Home);                                       // from before a restart
    CHECK(WHERE(GAME, G(FORWARDER, 1), P(On_Home, 1)) == On_Game);                // not in the diary: don't guess
}

static Card card_at(Playtime *t, Seen s, const Settings *set, long long now) {
    playtime_look(t, &s, now);
    return card_make(&s, t, set, now);
}

static void test_card(void) {
    Settings set = settings_first();
    Playtime t = { 0 };
    const Seen play = { GAME, "Smash", false, On_Game, false }, home = { GAME, "Smash", false, On_Home, false }, none = { 0, "", false, On_Home, true };
    const Seen nro = { GAME, "Smash", true, On_Album, false }, mine = { FORWARDER, "Pokémon Unbound", false, On_Game, true };
    char tail[40];
    Card c = card_at(&t, none, &set, 5000);
    CHECK(!strcmp(c.name, "HOME Menu") && !strcmp(c.line, "on Nintendo Switch · Docked") && c.since == 5000 && !c.game && !c.icon);
    c = card_at(&t, none, &set, 5100); CHECK(c.since == 5000);
    c = card_at(&t, play, &set, 5102); CHECK(c.since == 5102 && c.icon && c.total && !strcmp(c.line, "on Nintendo Switch · Handheld") && !strcmp(c.name, "Smash"));
    for (int i = 1; i <= 100; i++) c = card_at(&t, play, &set, 5102 + i * 37);    // 3700 seconds
    CHECK(c.since == 5102);
    c = card_at(&t, home, &set, 8804); CHECK(!strcmp(c.line, "Paused · HOME Menu · 1:01:42") && !c.since && !strcmp(c.note, "Smash (paused: HOME Menu)") && !c.total);
    c = card_at(&t, home, &set, 8900); CHECK(!strcmp(c.line, "Paused · HOME Menu · 1:01:42"));
    c = card_at(&t, nro, &set, 8910); CHECK(!strcmp(c.name, "Homebrew") && c.game == ALBUM_ID && !strcmp(c.line, "on Nintendo Switch (homebrew) · Handheld") && c.since == 8910 && !c.total);
    c = card_at(&t, play, &set, 9000); CHECK(c.since == 9000 - 3702);             // the time of the game is still there
    playtime_pause(&t, 9010);
    c = card_at(&t, play, &set, 40000); CHECK(c.since == 40000 - 3712);           // asleep in between
    c = card_at(&t, play, &set, 39000); CHECK(c.since == 39000 - 3712);           // somebody changed the clock
    c = card_at(&t, mine, &set, 39002); CHECK(!strcmp(c.line, "on Nintendo Switch (homebrew) · Docked") && c.since == 39002);
    Seen asleep = play; asleep.place = On_Sleep;
    c = card_make(&asleep, &t, &set, 39002); CHECK(!strncmp(c.line, "Paused · sleep mode", 18));

    set.on[Set_HbTag] = set.on[Set_Dock] = set.on[Set_Timer] = set.on[Set_Icon] = false;
    c = card_at(&t, mine, &set, 39004); CHECK(!strcmp(c.line, "on Nintendo Switch") && !c.since && !c.icon);
    set = settings_first(); set.on[Set_GameName] = false;
    c = card_at(&t, play, &set, 39010); CHECK(!strcmp(c.name, "Nintendo Switch") && !strcmp(c.line, "Playing a game · Handheld") && !c.icon && !c.total && !strstr(c.note, "Smash"));
    c = card_at(&t, home, &set, 39012); CHECK(!strstr(c.name, "Smash") && !strstr(c.note, "Smash") && !strstr(c.line, "Smash"));
    set = settings_first(); set.on[Set_Paused] = false; CHECK(card_at(&t, home, &set, 39014).hidden && !card_at(&t, play, &set, 39016).hidden);
    set.on[Set_Screens] = false; CHECK(card_at(&t, none, &set, 39018).hidden);
    set.on[Set_Enabled] = false; CHECK(card_at(&t, play, &set, 39020).hidden);
    card_total(tail, sizeof(tail), 152 * 60 + 5); CHECK(!strcmp(tail, " · 152 h total"));
    card_total(tail, sizeof(tail), 59); CHECK(!strcmp(tail, " · 59 min total"));
    card_total(tail, sizeof(tail), 0); CHECK(!tail[0]);
}

static void test_choice(void) {
    Choice ch = { 0 };
    Playtime t = { 0 };
    const Settings set = settings_first();
    const Seen play = { GAME, "Smash", false, On_Game, false }, home = { GAME, "Smash", false, On_Home, false }, other = { FORWARDER, "B", false, On_Game, false };
    int sent = 0;
#define LOOK(seen, now) ({ const Card c = card_at(&t, seen, &set, now); choice_take(&ch, &c); })
    CHECK(LOOK(play, 100));
    for (int i = 0; i < 50; i++) sent += LOOK(play, 102 + 2 * i);
    CHECK(!sent);
    CHECK(!LOOK(home, 204) && !LOOK(play, 206) && !LOOK(home, 208));              // only for a moment
    CHECK(LOOK(home, 210) && !LOOK(home, 212));
    CHECK(!LOOK(play, 214) && LOOK(play, 216));
    CHECK(LOOK(other, 218) && !strcmp(ch.shown.name, "B"));                       // a new game at once
}

static void file(const char *path, const char *s) { FILE *f = fopen(path, "w"); fputs(s, f); fclose(f); }
static int lines(const char *path) { int n = 0, c; FILE *f = fopen(path, "r"); while (f && (c = fgetc(f)) != EOF) n += c == '\n'; if (f) fclose(f); return n; }
static bool is(const char *path, const char *s) { char b[200] = ""; FILE *f = fopen(path, "r"); if (f) { size_t n = fread(b, 1, 199, f); b[n] = 0; fclose(f); } return !strncmp(b, s, strlen(s)); }

static void test_discord(void) {
    Card c = { .playing = true, .game = GAME, .name = "Smash \"Ultimate\"", .line = "on Nintendo Switch", .since = 999000 };
    // left over from before a restart: two good keys, one line of rubbish, one that is far too long
    FILE *f = fopen(SESSIONS_PATH, "w");
    fputs("OLDKEY-ONE\nru bb\x01ish line\n", f);
    for (int i = 0; i < 5000; i++) fputc('x', f);
    fputs("\nOLDKEY-TWO\n", f);
    fclose(f);
    remove(TOKEN_PATH);
    how = "module";
    CHECK(!discord_logged_in() && !discord_show(&c, "", ""));
    file(TOKEN_PATH, "LOGIN-0\n");
    CHECK(discord_logged_in() && discord_tidy() && n_keys == 0 && lines(SESSIONS_PATH) == 0);
    CHECK(is(TOKEN_PATH, "LOGIN-1") && status_clock_off > 1000000);

    waited = 0;
    CHECK(discord_show(&c, " · 5 h total", "https://example.test/a.png") && showing && lines(SESSIONS_PATH) == 1 && !waited);
    CHECK(discord_keep(&c, "", "") && lines(SESSIONS_PATH) == 1);
    CHECK(discord_show(&c, "", "") && waited == 2000 && lines(SESSIONS_PATH) == 1);
    CHECK(discord_tidy() && showing);                                             // must not touch the one that is shown
    pretend_now += 700000;                                                        // the key for a few days is over
    CHECK(discord_keep(&c, "", "") && is(TOKEN_PATH, "LOGIN-2"));
    free(access_key); access_key = strdup("WRONG");                               // Discord says 401: once more with a new key
    CHECK(discord_keep(&c, "", "") && is(TOKEN_PATH, "LOGIN-3"));

    how = "down";                                                                 // Discord has a problem: nothing is forgotten
    CHECK(!discord_clear() && !showing && lines(SESSIONS_PATH) == 1 && strstr(discord_why, "HTTP 503"));
    CHECK(!discord_show(&c, "", "") && !discord_tidy());
    how = "module";
    CHECK(discord_tidy() && lines(SESSIONS_PATH) == 0);

    CHECK(discord_show(&c, "", ""));
    remove(TOKEN_PATH);                                                           // the app: log out
    discord_logout();
    CHECK(!showing && !login && !access_key && !discord_logged_in() && lines(SESSIONS_PATH) == 0);

    file(TOKEN_PATH, "USED-UP");
    CHECK(!discord_show(&c, "", "") && strstr(discord_why, "log in again") && same_text(refused, "USED-UP"));
    CHECK(!discord_show(&c, "", "") && is(TOKEN_PATH, "USED-UP"));                // doesn't ask Discord again
    file(TOKEN_PATH, "LOGIN-0");
    CHECK(discord_show(&c, "", "") && discord_clear());
    remove(TOKEN_PATH);
    discord_logout();
}

int main(void) {
    curl_global_init(CURL_GLOBAL_DEFAULT);
    test_place(); test_card(); test_choice(); test_discord();
    curl_global_cleanup();
    printf(wrong ? "module: %d wrong\n" : "module: all good\n", wrong);
    return wrong != 0;
}
