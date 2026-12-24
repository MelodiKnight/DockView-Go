// Every screen of the app as a picture, in both languages, and a check that touch hits the right thing.
// The "pictures" job in .github/workflows/build.yml shows how to build it.
//   preview <folder for the pictures> [icons of games...]
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui.h"
#include "qrcodegen.h"

static const char *dir = ".";
static int bad;
#define CHECK(x) do { if (!(x)) { printf("WRONG: %s (line %d)\n", #x, __LINE__); bad++; } } while (0)

static UiHome H;
static UiPage P;
static UiScan Sc;
static UiLine Lines[UI_LINES];
static int n_lines, done_, total_;
static bool newest_;
static const UiButton HOME_B[2][4] = { { { '-', "Turn off" }, { '+', "Close" }, { 'A', "OK" }, { 0, 0 } }, { { '-', "オフにする" }, { '+', "おわる" }, { 'A', "決定" }, { 0, 0 } } };
static const UiButton PAGE_B[2][3] = { { { 'B', "Back" }, { 'A', "OK" }, { 0, 0 } }, { { 'B', "もどる" }, { 'A', "決定" }, { 0, 0 } } };

static void draw(int kind) {
    int l = ui_lang() == Lang_Ja;
    H.buttons = HOME_B[l]; P.buttons = PAGE_B[l]; Sc.buttons = PAGE_B[l];
    ui_frame_begin();
    if (kind == 0) ui_home(&H);
    if (kind == 1) ui_page(&P);
    if (kind == 2) ui_scan(&Sc);
    if (kind == 3) ui_lines(tr(T_IconsTitle), Lines, n_lines, newest_, done_, total_, PAGE_B[l]);
}
static void settle(int kind) { for (int f = 0; f < 45; f++) { draw(kind); ui_frame_end(); SDL_Delay(11); } }
static void shot(int kind, const char *name) {
    char path[512];
    settle(kind);
    snprintf(path, sizeof(path), "%s/%s_%s.bmp", dir, name, ui_lang() == Lang_Ja ? "ja" : "en");
    draw(kind);
    ui_screenshot(path);
    ui_frame_end();
}
static int tap(int kind, int x, int y) {
    settle(kind);
    CHECK(ui_touch(true, x, y) == 0);
    draw(kind); ui_frame_end();
    return ui_touch(false, 0, 0);
}

static void qr(const char *link) {
    static uint8_t squares[64 * 64];
    uint8_t code[qrcodegen_BUFFER_LEN_FOR_VERSION(6)], work[sizeof(code)];
    Sc.qr = squares;
    Sc.qr_size = qrcodegen_encodeText(link, work, code, qrcodegen_Ecc_LOW, 1, 6, qrcodegen_Mask_AUTO, true) ? qrcodegen_getSize(code) : 0;
    for (int i = 0; i < Sc.qr_size * Sc.qr_size; i++) squares[i] = qrcodegen_getModule(code, i % Sc.qr_size, i / Sc.qr_size);
}

static void load(int slot, const char *file) {
    size_t size = 0;
    void *data = SDL_LoadFile(file, &size);
    if (data) ui_picture(slot, data, size);
    SDL_free(data);
}

int main(int argc, char **argv) {
    if (argc > 1) dir = argv[1];
    if (!ui_init(Lang_En)) { fprintf(stderr, "ui_init failed: %s\n", SDL_GetError()); return 1; }
    // pictures: the app's own icon, or files given after the folder
    for (int i = 0; i <= UI_STRIP; i++) load(i, argc > 2 + i ? argv[2 + i] : "icon.jpg");

    static bool set[Set_Count];
    for (int i = 0; i < Set_Count; i++) set[i] = settings_first().on[i];
    const UiGame game = { .name = "Hollow Knight: Silksong", .minutes = 41 * 60, .elapsed = 5047 };
    static const int order[] = { Set_GameName, Set_Icon, Set_Timer, Set_Dock, Set_Playtime, Set_Paused, Set_PausedTime, Set_Screens, Set_HbTag };
    UiRow show[9], few[3];

    for (int l = 0; l < 2; l++) {
        ui_set_lang(l ? Lang_Ja : Lang_En);
        H = (UiHome){ .sel = 1, .mark = -1, .game = game, .clock = "21:47   76%" };
        H.under[0] = tr(T_On); H.under[1] = l ? "9 / 9 オン" : "9 of 9 on"; H.under[2] = l ? "4個 送信済み" : "4 sent"; H.under[3] = "MelodiKnight"; H.under[4] = NULL;
        shot(0, "1_home");
        H.sel = 3; H.mark = 3; H.lead = tr(T_StartHere); H.line = tr(T_StartHereHow); H.under[3] = tr(T_NoLogin); H.under[0] = tr(T_NoLogin); H.under[2] = tr(T_NoLink);
        shot(0, "2_home_first");
        H.lead = NULL; H.game.name = "A Game With a Really Long Name: The Complete Collection - Definitive Anniversary Edition"; H.msg = tr(T_MsgOff); H.tone = Tone_Warn;
        shot(0, "3_home_long");

        P = (UiPage){ .page = Page_Status, .state = tr(T_Connected), .game = game, .set = set, .user = "MelodiKnight", .rows = few, .note = tr(T_StatusNote) };
        few[0] = (UiRow){ tr(T_StatusRow), tr(T_On), true, tr_setting_help(Set_Enabled) };
        few[1] = (UiRow){ tr_setting(Set_BatterySaver), tr(T_Off), false, tr_setting_help(Set_BatterySaver) };
        P.n = 2;
        shot(1, "4_status");
        set[Set_Enabled] = false; few[0].value = tr(T_Off); few[0].lit = false; P.state = tr(T_NotRunning); P.state_tone = Tone_Warn;
        shot(1, "5_status_off");
        set[Set_Enabled] = true; P.state = tr(T_Connected); P.state_tone = Tone_Normal; P.note = NULL;

        for (int i = 0; i < 9; i++) show[i] = (UiRow){ tr_setting(order[i]), tr(T_On), true, tr_setting_help(order[i]) };
        P.page = Page_Show; P.rows = show; P.n = 9; P.sel = 3;
        set[Set_Dock] = false; show[3].value = tr(T_Off); show[3].lit = false;
        shot(1, "6_show");
        set[Set_Dock] = true; P.sel = 8;
        shot(1, "7_show_end");
        P.sel = 0; set[Set_GameName] = false;
        shot(1, "8_show_noname");
        set[Set_GameName] = true;

        P.page = Page_Icons; P.rows = few; P.n = 3; P.sel = 0; P.strip = 3; P.strip_more = 13;
        few[0] = (UiRow){ tr(T_SendNew), l ? "16個 送信済み" : "16 sent", true, tr(T_HelpSendNew) };
        few[1] = (UiRow){ tr(T_SendAll), NULL, false, tr(T_HelpSendAll) };
        few[2] = (UiRow){ tr(T_Link), tr(T_LinkSaved), true, tr(T_HelpLink) };
        shot(1, "9_icons");
        P.strip = P.strip_more = 0; P.sel = 2; few[2].value = tr(T_LinkMissing); few[2].lit = false;
        shot(1, "10_icons_none");

        P.page = Page_Account; P.n = 2; P.sel = 0;
        few[0] = (UiRow){ tr(T_Logout), NULL, false, tr(T_HelpLogout) };
        few[1] = (UiRow){ tr(T_Language), tr(T_LanguageName), true, tr(T_HelpLanguage) };
        shot(1, "11_account");
        P.user = NULL; P.in_list = true; few[0].label = tr(T_Login); P.state = tr(T_NoLogin); P.state_tone = Tone_Warn;
        shot(1, "12_account_out");
        P.user = "MelodiKnight"; P.in_list = false; P.state = tr(T_Connected); P.state_tone = Tone_Normal;

        P.page = Page_Help; P.n = 3; P.note = tr(T_StatusNotShowing);
        few[0] = (UiRow){ tr(T_Test), NULL, false, tr(T_HelpTest) };
        few[1] = (UiRow){ tr(T_Log), NULL, false, tr(T_HelpLog) };
        few[2] = (UiRow){ tr(T_Update), NULL, false, tr(T_HelpUpdate) };
        shot(1, "13_help");
        P.note = NULL;

        qr("https://discord.com/activate?user_code=ABCD-EFGH");
        Sc = (UiScan){ tr(T_LoginTitle), tr(T_LoginStep), tr(T_LoginHead), tr(T_LoginText), tr(T_LoginOr), "ABCD-EFGH", tr(T_LoginWait), false, Sc.qr, Sc.qr_size, NULL };
        shot(2, "14_login");
        qr("http://192.168.100.100:6980/abcdefgh");
        Sc = (UiScan){ tr(T_LinkTitle), NULL, tr(T_LinkHead), tr(T_LinkText), tr(T_LinkOr), "192.168.100.100:6980/abcdefgh", tr(T_LinkWait), true, Sc.qr, Sc.qr_size, NULL };
        shot(2, "15_link");
        for (n_lines = 0; n_lines < UI_LINES; n_lines++) {
            UiLine *x = &Lines[n_lines];
            *x = (UiLine){ n_lines % 5 ? Tone_Good : Tone_Bad, false, "" };
            snprintf(x->text, sizeof(x->text), n_lines % 5 ? "%d Hollow Knight: Silksong" : "%d A long line that wraps: the connection was closed while the picture was on its way to Discord, so this one has to be sent again when the internet is back and Discord answers as it should", n_lines);
        }
        newest_ = true; done_ = 9; total_ = 24;
        shot(3, "16_sending");
        static const UiLine checks[] = { { Tone_Info, false, "DockView Go 0.1.0, console 22.1.0, Atmosphere 1.11.2" }, { Tone_Good, true, "The background part is on the SD card" }, { Tone_Bad, true, "It is not running: press Y to start it" },
            { Tone_Good, true, "Logged in to Discord" }, { Tone_Bad, false, "Now: Can't reach Discord: Couldn't resolve host name" }, { Tone_Info, false, "What happened last, newest first:" }, { Tone_Normal, false, "[23:31:00] [Discord] cURL request failed: Couldn't resolve host name" } };
        memcpy(Lines, checks, sizeof(checks));
        n_lines = sizeof(checks) / sizeof(*checks); newest_ = false; total_ = 0;
        shot(3, "17_problem");
    }

    // touch: every place answers with the right thing
    ui_set_lang(Lang_En);
    H.msg = NULL;
    for (int i = 0; i < Page_Count; i++) CHECK(tap(0, 84 + i * 226 + 100, 300) == Hit_Tile + i);
    CHECK(tap(0, 1200, 684) == Hit_Button + 'A');
    CHECK(tap(0, 1080, 684) == Hit_Button + '+');
    CHECK(tap(0, 640, 540) == Hit_None);
    P.page = Page_Show; P.rows = show; P.n = 9; P.sel = 0; P.in_list = false;
    for (int i = 0; i < Page_Count; i++) CHECK(tap(1, 200, 116 + i * 66 + 30) == Hit_List + i);
    CHECK(tap(1, 800, 329 + 27) == Hit_Row);
    CHECK(tap(1, 800, 329 + 55 + 27) == Hit_Row + 1);
    // pull the rows up: the last one comes into sight, and letting go chooses nothing
    settle(1);
    for (int y = 600; y > 200; y -= 20) { ui_touch(true, 800, y); draw(1); ui_frame_end(); }
    CHECK(ui_touch(false, 0, 0) == Hit_None);
    CHECK(tap(1, 800, 600) == Hit_Row + 8);
    ui_exit();
    printf(bad ? "%d wrong\n" : "touch ok\n", bad);
    return bad ? 1 : 0;
}
