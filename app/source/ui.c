// DockView Go app - the menu (SDL2 + SDL_ttf + SDL_image).
//
// A start screen with tiles like the HOME Menu, and pages like System Settings. Grey symbols; blue marks what is
// selected or on. The pictures are made by art/make_art.py and art/make_symbols.py into romfs/.

#include "ui.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>

#ifdef __SWITCH__
#include <switch.h>
#define ART "romfs:/"
#else
#define ART "romfs/"
#endif

#define SCREEN_W 1280
#define SCREEN_H 720

// --- every text of the app: English, Japanese ---------------------------------

static Lang lang_now = Lang_En;

static const char *const strings[T_Count][2] = {
    [T_Status]       = { "Status", "ステータス" },
    [T_Show]         = { "What to show", "表示内容" },
    [T_Icons]        = { "Icons", "アイコン" },
    [T_Account]      = { "Account", "アカウント" },
    [T_Help]         = { "Help", "ヘルプ" },
    [T_On]           = { "On", "オン" },
    [T_Off]          = { "Off", "オフ" },
    [T_OK]           = { "OK", "決定" },
    [T_Back]         = { "Back", "もどる" },
    [T_Close]        = { "Close", "おわる" },
    [T_Cancel]       = { "Cancel", "やめる" },
    [T_Stop]         = { "Stop", "中止" },
    [T_TurnOn]       = { "Turn on", "オンにする" },
    [T_TurnOff]      = { "Turn off", "オフにする" },
    [T_Start]        = { "Start it now", "今すぐ起動" },
    [T_Connected]    = { "Connected to Discord", "Discordに接続中" },
    [T_NoLogin]      = { "Not logged in", "未ログイン" },
    [T_NoInternet]   = { "No internet", "インターネット未接続" },
    [T_NotRunning]   = { "Not running in the background", "バックグラウンドで停止中" },
    [T_Unsure]       = { "Discord has a problem, see Help", "Discordで問題発生（ヘルプを確認）" },
    [T_OnOf]         = { "%d of %d on", "%d / %d オン" },
    [T_IconsSent]    = { "%d sent", "%d個 送信済み" },
    [T_NoLink]       = { "No link yet", "リンク未設定" },
    [T_NewVersion]   = { "%s is out", "%s があります" },
    [T_LastGame]     = { "Last game", "最後に遊んだゲーム" },
    [T_NoGame]       = { "No game played yet", "まだゲームがありません" },
    [T_Playtime]     = { "%d h total", "合計 %d時間" },
    [T_PlaytimeMin]  = { "%d min total", "合計 %d分" },
    [T_StartHere]    = { "Start here", "はじめに" },
    [T_StartHereHow] = { "Open Account and log in with Discord", "「アカウント」からDiscordにログインしてください" },
    [T_Preview]      = { "Preview with your last game", "最後に遊んだゲームでのプレビュー" },
    [T_StatusRow]    = { "Show my status on Discord", "Discordにステータスを表示" },
    [T_StatusOffCard]= { "Your friends see nothing right now", "現在、フレンドには何も表示されません" },
    [T_StatusNote]   = { "Your status updates by itself. You can close this app.", "ステータスは自動で更新されます。このアプリは閉じても大丈夫です。" },
    [T_StatusNotShowing] = { "Not on your profile? In Discord, open Settings > Activity Privacy and share your activity.",
                             "表示されないときは、Discordの設定 > アクティビティのプライバシーで共有をオンにしてください。" },
    [T_IconsOnDiscord] = { "Your games on Discord", "Discordにあるゲーム" },
    [T_IconsNone]    = { "No icons sent yet", "まだアイコンを送信していません" },
    [T_SendNew]      = { "Send new icons", "新しいアイコンを送信" },
    [T_SendAll]      = { "Send all again", "すべて送信し直す" },
    [T_Link]         = { "Webhook link", "Webhookリンク" },
    [T_LinkSaved]    = { "Saved", "保存済み" },
    [T_LinkMissing]  = { "Missing", "未設定" },
    [T_Login]        = { "Log in with Discord", "Discordにログインする" },
    [T_Logout]       = { "Log out", "ログアウト" },
    [T_LoggedInAs]   = { "Logged in as", "このアカウント" },
    [T_Language]     = { "Language", "言語" },
    [T_LanguageName] = { "English", "日本語" },
    [T_Test]         = { "Test the connection", "接続をテスト" },
    [T_Log]          = { "Find a problem", "問題を調べる" },
    [T_Update]       = { "Check for updates", "更新を確認" },
    [T_UpdateTo]     = { "Update to %s", "%s に更新" },
    [T_MadeBy]       = { "Made by MelodiKnight", "制作: MelodiKnight" },
    [T_HelpStart]    = { "Starts the part that updates your status.", "ステータスを更新する機能を起動します。" },
    [T_HelpSendNew]  = { "New games, and icons you changed.", "新しいゲームと、変更したアイコンだけを送ります。" },
    [T_HelpSendAll]  = { "About a second for each game.", "1つにつき約1秒かかります。" },
    [T_HelpLink]     = { "Discord needs it to show your icons. You enter it on your phone.", "アイコンの表示に必要です。スマホで入力できます。" },
    [T_HelpLogin]    = { "Once, with your phone. Then it works by itself.", "スマホで一度だけ。あとは自動で動作します。" },
    [T_HelpLogout]   = { "Your status disappears from Discord.", "Discordからステータスが消えます。" },
    [T_HelpLanguage] = { "English / 日本語", "English / 日本語" },
    [T_HelpTest]     = { "Shows a test status on Discord until you go back.", "戻るまで、テスト用のステータスを表示します。" },
    [T_HelpLog]      = { "Checks everything and shows what happened last.", "状態と最近の記録を確認します。" },
    [T_HelpUpdate]   = { "Gets the newest version from GitHub.", "GitHubから最新版を入手します。" },
    [T_LoginTitle]   = { "Connect to Discord", "Discordに接続" },
    [T_LoginStep]    = { "Step 1 of 2", "ステップ 1 / 2" },
    [T_LoginHead]    = { "Scan with your phone", "スマホで読み取ってください" },
    [T_LoginText]    = { "Discord opens and asks if DockView may show your status.", "Discordが開き、ステータスの表示を許可するか確認されます。" },
    [T_LoginOr]      = { "No phone? Open discord.com/activate and type", "または discord.com/activate を開いて入力" },
    [T_LoginWait]    = { "Waiting for your phone...", "スマホを待っています…" },
    [T_LinkTitle]    = { "Webhook link", "Webhookリンク" },
    [T_LinkHead]     = { "Scan with your phone", "スマホで読み取ってください" },
    [T_LinkText]     = { "Paste the link on the page that opens. Your phone must be on the same Wi-Fi.", "開いたページにリンクを貼り付けてください。スマホは同じWi-Fiに接続してください。" },
    [T_LinkOr]       = { "Or open this in a browser", "またはブラウザで開く" },
    [T_LinkWait]     = { "Waiting for the link...", "リンクを待っています…" },
    [T_LinkKeep]     = { "Whoever has the link can post there, so keep it to yourself.", "リンクは他の人に教えないでください。" },
    [T_IconsTitle]   = { "Sending icons", "アイコンを送信中" },
    [T_LogTitle]     = { "Find a problem", "問題を調べる" },
    [T_TestTitle]    = { "Test the connection", "接続をテスト" },
    [T_UpdateTitle]  = { "Update", "更新" },
    [T_MsgSaved]     = { "Saved. Discord follows in a few seconds.", "保存しました。数秒でDiscordに反映されます。" },
    [T_MsgOn]        = { "Your status is on.", "ステータスをオンにしました。" },
    [T_MsgOff]       = { "Your status is off. It disappears in a few seconds.", "ステータスをオフにしました。数秒で消えます。" },
    [T_MsgLoggedOut] = { "You are logged out.", "ログアウトが完了しました。" },
    [T_MsgNoWifi]    = { "No internet. Connect to Wi-Fi first.", "先にWi-Fiに接続してください。" },
    [T_MsgLoginOk]   = { "Hi %s! Start a game and it shows up on Discord.", "%s さん、ゲームを起動するとDiscordに表示されます。" },
    [T_MsgLoginNext] = { "Hi %s! Now add the webhook link for your icons.", "%s さん、次はアイコン用のWebhookリンクを設定してください。" },
    [T_MsgLoginFail] = { "The login didn't work. Try again.", "ログインできませんでした。もう一度お試しください。" },
    [T_MsgLinkSaved] = { "Link saved. Now send your icons.", "リンクを保存しました。アイコンを送信してください。" },
    [T_MsgLinkFail]  = { "Can't open the page for your phone.", "スマホ用のページを開けませんでした。" },
    [T_MsgStarted]   = { "Started.", "起動しました。" },
    [T_MsgStartFail] = { "It didn't start. Restart the console.", "起動できませんでした。本体を再起動してください。" },
};

static const char *const setting_help[Set_Count][2] = {
    [Set_Enabled]      = { "Turns everything on or off.", "すべてをオン / オフします。" },
    [Set_Paused]       = { "When you leave a game open and go to the HOME Menu.", "ゲームを開いたままHOMEメニューに戻ったとき。" },
    [Set_Screens]      = { "When no game is open.", "ゲームを起動していないとき。" },
    [Set_Timer]        = { "How long you have been playing.", "遊んでいる時間を表示します。" },
    [Set_Icon]         = { "The game's icon from your console.", "本体にあるゲームのアイコンを表示します。" },
    [Set_GameName]     = { "Off: your friends only see that you play a game.", "オフにすると、ゲーム名は表示されません。" },
    [Set_Dock]         = { "Adds Docked or Handheld.", "「Docked（TV）」か「Handheld（携帯）」を表示します。" },
    [Set_Playtime]     = { "Adds the hours you have played this game.", "そのゲームの合計プレイ時間を表示します。" },
    [Set_PausedTime]   = { "Adds the time you had played before the pause.", "一時停止までのプレイ時間を表示します。" },
    [Set_HbTag]        = { "Adds (homebrew) to homebrew.", "自作ソフトに「(homebrew)」と表示します。" },
    [Set_BatterySaver] = { "Checks less often, and stops while the console sleeps.", "確認の間隔を長くし、スリープ中は停止します。" },
};

void ui_set_lang(Lang lang) { lang_now = lang; }
Lang ui_lang(void) { return lang_now; }
const char *tr(TextId id) { return strings[id][lang_now]; }
const char *tr_setting(int s) { return setting_label(s, lang_now); }
const char *tr_setting_help(int s) { return setting_help[s][lang_now]; }

// --- colours, fonts and pictures ------------------------------------------------

static SDL_Window *window;
static SDL_Renderer *canvas;
static SDL_Texture *t_half, *t_on, *t_big, *t_small, *t_pic[1 + UI_STRIP];
static float g_time, g_dt;        // seconds
static uint32_t g_ms;

enum { F_Small, F_Text, F_Row, F_Name, F_Title, F_Big, F_Code, F_Count };
static const int font_px[F_Count] = { 18, 20, 23, 26, 30, 40, 56 };
static TTF_Font *g_font[F_Count];

static const SDL_Color C_Back   = { 13, 14, 20, 255 };
static const SDL_Color C_Side   = { 20, 22, 31, 255 };
static const SDL_Color C_Tile   = { 26, 29, 40, 255 };
static const SDL_Color C_Card   = { 29, 31, 42, 255 };
static const SDL_Color C_Sel    = { 22, 26, 37, 255 };
static const SDL_Color C_Ink    = { 243, 245, 250, 255 };
static const SDL_Color C_Text   = { 201, 206, 222, 255 };
static const SDL_Color C_Dim    = { 154, 161, 181, 255 };
static const SDL_Color C_Grey   = { 170, 176, 192, 255 };
static const SDL_Color C_Line   = { 255, 255, 255, 28 };
static const SDL_Color C_Edge   = { 255, 255, 255, 48 };
static const SDL_Color C_Blue   = { 10, 185, 230, 255 };
static const SDL_Color C_Timer  = { 89, 209, 138, 255 };
static const SDL_Color C_Good   = { 126, 211, 156, 255 };
static const SDL_Color C_Warn   = { 236, 188, 104, 255 };
static const SDL_Color C_Bad    = { 240, 122, 106, 255 };
static const SDL_Color C_Info   = { 142, 190, 226, 255 };

static SDL_Texture *art(const char *file) {
    char path[64];
    snprintf(path, sizeof(path), ART "%s", file);
    return IMG_LoadTexture(canvas, path);
}

// The console's own font has English and Japanese. On a PC any font with both will do.
static bool fonts_open(void) {
    int have = 0;
#ifdef __SWITCH__
    PlFontData own;
    if (R_FAILED(plInitialize(PlServiceType_User))) return false;
    if (R_FAILED(plGetSharedFontByType(&own, PlSharedFontType_Standard))) return false;
#define OPEN(px) TTF_OpenFontRW(SDL_RWFromConstMem(own.address, (int)own.size), 1, px)
#else
    const char *own = getenv("UI_FONT");
    if (!own) own = "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc";
#define OPEN(px) TTF_OpenFont(own, px)
#endif
    for (int i = 0; i < F_Count; i++) have += (g_font[i] = OPEN(font_px[i])) != NULL;
    return have == F_Count;
}

bool ui_init(Lang lang) {
    ui_set_lang(lang);
    if (SDL_Init(SDL_INIT_VIDEO) || TTF_Init()) return false;
    IMG_Init(IMG_INIT_JPG | IMG_INIT_PNG);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    window = SDL_CreateWindow("DockView Go", 0, 0, SCREEN_W, SCREEN_H, 0);
    const Uint32 ways[] = { SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC, SDL_RENDERER_SOFTWARE };
    for (int i = 0; window && !canvas && i < 2; i++) canvas = SDL_CreateRenderer(window, -1, ways[i]);
    if (!canvas || !fonts_open()) return false;
    SDL_SetRenderDrawBlendMode(canvas, SDL_BLENDMODE_BLEND);
#ifdef __SWITCH__
    romfsInit();
#endif
    t_half = art("half.png");
    t_on = art("on.png");
    t_big = art("symbols_big.png");
    t_small = art("symbols_small.png");
#ifdef __SWITCH__
    romfsExit();                  // the pictures come from this .nro; an update can only replace it while it is closed
#endif
    return true;
}

// --- text --------------------------------------------------------------------------
//
// Making a picture of a text is slow, showing it again is not. So the last ones are kept.

typedef struct { char *text; int font, w, h; Uint32 color, seen; SDL_Texture *tex; } Word;
static Word words[192];
static Uint32 frame_no;

static void word_drop(Word *w) {
    if (w->tex) SDL_DestroyTexture(w->tex);
    free(w->text);
    memset(w, 0, sizeof(*w));
}

static const Word *word(int font, SDL_Color c, const char *s) {
    const Uint32 color = (Uint32)c.r << 16 | (Uint32)c.g << 8 | c.b;
    Word *spare = words;
    for (Word *w = words; w < words + sizeof(words) / sizeof(*words); w++) {
        if (w->text && w->font == font && w->color == color && !strcmp(w->text, s)) { w->seen = frame_no; return w; }
        if (w->seen < spare->seen) spare = w;
    }
    word_drop(spare);
    SDL_Surface *drawn = TTF_RenderUTF8_Blended(g_font[font], s, c);
    if (!drawn) return NULL;
    *spare = (Word){ strdup(s), font, drawn->w, drawn->h, color, frame_no, SDL_CreateTextureFromSurface(canvas, drawn) };
    SDL_FreeSurface(drawn);
    return spare->tex ? spare : NULL;
}

static int text_w(int font, const char *s) {
    int w = 0;
    if (s && *s) TTF_SizeUTF8(g_font[font], s, &w, NULL);
    return w;
}

// align: 0 starts at x, 1 is centred on it, 2 ends there. y is the top. Returns the width.
static int text(int x, int y, int font, SDL_Color c, int align, const char *s) {
    const Word *w = s && *s ? word(font, c, s) : NULL;
    if (!w) return 0;
    const SDL_Rect at = { x - w->w * align / 2, y, w->w, w->h };
    SDL_RenderCopy(canvas, w->tex, NULL, &at);
    return w->w;
}

// the same, but y is the middle of the line
static int textm(int x, int y, int font, SDL_Color c, int align, const char *s) {
    const Word *w = s && *s ? word(font, c, s) : NULL;
    return w ? text(x, y - w->h / 2, font, c, align, s) : 0;
}

// s, or its beginning with "..." when it is wider than w. The result is good until the 4th call after this one.
static const char *fit(int font, const char *s, int w) {
    static char bufs[4][256];
    static int at;
    if (!s || text_w(font, s) <= w) return s;
    char *b = bufs[at++ & 3];
    size_t n = strlen(s);
    if (n > 240) n = 240;
    while (n > 0) {
        while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) n--;       // never inside a character
        memcpy(b, s, n);
        strcpy(b + n, "...");
        if (text_w(font, b) <= w) break;
        if (n) n--;
    }
    return b;
}

// Text over several lines; y is the top. Returns the height. draw false: only measure.
static int para_do(bool draw, int x, int y, int w, int font, SDL_Color c, const char *s) {
    const int step = font_px[font] * 14 / 10;
    int y0 = y;
    while (s && *s) {
        size_t n = 0, good = 0;
        char line[256];
        while (s[n] && n < sizeof(line) - 5) {
            size_t k = n + 1;
            while (((unsigned char)s[k] & 0xC0) == 0x80) k++;
            memcpy(line, s, k);
            line[k] = 0;
            if (n && text_w(font, line) > w) break;
            if (!s[k] || s[k] == ' ' || (unsigned char)s[n] >= 0xE3) good = k;     // Japanese may break anywhere
            n = k;
        }
        if (!s[n]) good = n;
        if (!good) good = n;
        memcpy(line, s, good);
        line[good] = 0;
        if (draw) text(x, y, font, c, 0, line);
        y += step;
        s += good;
        while (*s == ' ') s++;
    }
    return y - y0;
}
static int para(int x, int y, int w, int font, SDL_Color c, const char *s) { return para_do(true, x, y, w, font, c, s); }

// --- soft shapes ---------------------------------------------------------------------
//
// SDL only draws hard rectangles. Each round corner is a small white picture, made once and coloured when drawn.

enum { S_Fill, S_Ring, S_Glow };
typedef struct { int kind, r, t, m; SDL_Texture *tex; } Shape;
static Shape shapes[32];
static int n_shapes;

// t: thickness of the ring, or reach of the glow
static Shape *shape(int kind, int r, int t) {
    for (int i = 0; i < n_shapes; i++)
        if (shapes[i].kind == kind && shapes[i].r == r && shapes[i].t == t) return &shapes[i];
    if (n_shapes == (int)(sizeof(shapes) / sizeof(*shapes))) return NULL;
    const int m = (kind == S_Glow ? r + t : r) + 1, size = 2 * m + 2;
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, size, size, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!s) return NULL;
    const float mid = (size - 1) / 2.0f, half = kind == S_Glow ? size / 2.0f - t : size / 2.0f;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float qx = fabsf(x - mid) - (half - r), qy = fabsf(y - mid) - (half - r);
            float ax = qx > 0 ? qx : 0, ay = qy > 0 ? qy : 0, big = qx > qy ? qx : qy;
            float d = sqrtf(ax * ax + ay * ay) + (big < 0 ? big : 0) - r;           // distance to the edge, inside < 0
            float a = 0.5f - d;
            if (kind == S_Ring) { float in = d + t + 0.5f; if (in < a) a = in; }
            if (kind == S_Glow) { a = d <= 0 ? 1 : 1 - d / t; a = a > 0 ? a * a : 0; }
            a = a < 0 ? 0 : a > 1 ? 1 : a;
            ((uint32_t *)((uint8_t *)s->pixels + y * s->pitch))[x] = (uint32_t)(a * 255 + 0.5f) << 24 | 0xFFFFFF;
        }
    Shape *sh = &shapes[n_shapes];
    sh->tex = SDL_CreateTextureFromSurface(canvas, s);
    SDL_FreeSurface(s);
    if (!sh->tex) return NULL;
    SDL_SetTextureBlendMode(sh->tex, SDL_BLENDMODE_BLEND);
    sh->kind = kind; sh->r = r; sh->t = t; sh->m = m;
    n_shapes++;
    return sh;
}

static void stretch(Shape *s, int x, int y, int w, int h, SDL_Color c) {
    if (!s) return;
    int m = s->m, mx = m < w / 2 ? m : w / 2, my = m < h / 2 ? m : h / 2;
    SDL_SetTextureColorMod(s->tex, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(s->tex, c.a);
    const int sx[3] = { 0, m, m + 2 }, sw[3] = { m, 2, m }, dx[3] = { x, x + mx, x + w - mx }, dw[3] = { mx, w - 2 * mx, mx };
    const int dy[3] = { y, y + my, y + h - my }, dh[3] = { my, h - 2 * my, my };
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 3; i++) {
            if (dw[i] <= 0 || dh[j] <= 0) continue;
            SDL_Rect a = { sx[i], sx[j], sw[i], sw[j] }, b = { dx[i], dy[j], dw[i], dh[j] };
            SDL_RenderCopy(canvas, s->tex, &a, &b);
        }
}

static void fill(int x, int y, int w, int h, SDL_Color c) {
    SDL_SetRenderDrawColor(canvas, c.r, c.g, c.b, c.a);
    SDL_Rect r = { x, y, w, h };
    SDL_RenderFillRect(canvas, &r);
}
static void box(int x, int y, int w, int h, int r, SDL_Color c) { stretch(shape(S_Fill, r, 0), x, y, w, h, c); }

static void symbol(int page, bool big, int x, int y, SDL_Color c) {
    SDL_Texture *t = big ? t_big : t_small;
    int s = big ? 104 : 36;
    if (!t) return;
    SDL_Rect a = { page * s, 0, s, s }, b = { x, y, s, s };
    SDL_SetTextureColorMod(t, c.r, c.g, c.b);
    SDL_RenderCopy(canvas, t, &a, &b);
}

static void picture(SDL_Texture *t, int x, int y, int s, int alpha) {
    if (!t) { box(x, y, s, s, s / 9, (SDL_Color){ 58, 62, 77, alpha }); return; }
    SDL_Rect r = { x, y, s, s };
    SDL_SetTextureAlphaMod(t, alpha);
    SDL_RenderCopy(canvas, t, NULL, &r);
}

void ui_picture(int slot, const void *data, size_t size) {
    if (slot < 0 || slot > UI_STRIP) return;
    if (t_pic[slot]) { SDL_DestroyTexture(t_pic[slot]); t_pic[slot] = NULL; }
    if (!data) return;
    SDL_Surface *raw = IMG_Load_RW(SDL_RWFromConstMem(data, (int)size), 1);
    SDL_Surface *s = raw ? SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ARGB8888, 0) : NULL;
    if (raw) SDL_FreeSurface(raw);
    if (!s) return;
    // round the corners in the picture itself
    const float r = s->w / 9.0f, hw = s->w / 2.0f, hh = s->h / 2.0f;
    for (int y = 0; y < s->h; y++)
        for (int x = 0; x < s->w; x++) {
            float qx = fabsf(x + 0.5f - hw) - (hw - r), qy = fabsf(y + 0.5f - hh) - (hh - r);
            if (qx <= 0 || qy <= 0) continue;
            float a = 0.5f - (sqrtf(qx * qx + qy * qy) - r);
            a = a < 0 ? 0 : a > 1 ? 1 : a;
            uint32_t *p = (uint32_t *)((uint8_t *)s->pixels + y * s->pitch) + x;
            *p = (*p & 0xFFFFFF) | (uint32_t)((*p >> 24) * a) << 24;
        }
    t_pic[slot] = SDL_CreateTextureFromSurface(canvas, s);
    SDL_FreeSurface(s);
    if (t_pic[slot]) SDL_SetTextureBlendMode(t_pic[slot], SDL_BLENDMODE_BLEND);
}

// --- touch -----------------------------------------------------------------------------

typedef struct { int id, x, y, w, h; } Hit;
static Hit hits[48];
static int n_hits, pressed;
static float scroll, scroll_to, scroll_max;      // the rows of a page, in pixels
static bool dragging, follow;                    // follow: keep the selected row visible

static void hit(int id, int x, int y, int w, int h) {
    if (n_hits < (int)(sizeof(hits) / sizeof(*hits))) hits[n_hits++] = (Hit){ id, x, y, w, h };
}

int ui_touch(bool down, int x, int y) {
    static bool was;
    static int x0, y0, last_y;
    int out = 0;
    if (down && !was) {
        x0 = x; y0 = last_y = y;
        dragging = false;
        pressed = 0;
        for (int i = n_hits - 1; i >= 0 && !pressed; i--)
            if (x >= hits[i].x && x < hits[i].x + hits[i].w && y >= hits[i].y && y < hits[i].y + hits[i].h) pressed = hits[i].id;
    } else if (down) {
        if (abs(x - x0) > 18 || abs(y - y0) > 18) { dragging = true; pressed = 0; }
        if (dragging && scroll_max > 0 && x0 > 380) {
            scroll_to -= y - last_y;
            scroll_to = scroll_to < 0 ? 0 : scroll_to > scroll_max ? scroll_max : scroll_to;
            scroll = scroll_to;
            follow = false;
        }
        last_y = y;
    } else if (was) {
        out = pressed;
        pressed = 0;
        dragging = false;
    }
    was = down;
    return out;
}

// --- the frame around what is selected ---------------------------------------------------

static float fx, fy, fw, fh;
static int frame_place = -1;                      // which screen the frame is on
static uint32_t place_ms;                         // when that screen opened

static float glide(float from, float to, float speed) {
    float v = from + (to - from) * (1 - expf(-speed * g_dt));
    return fabsf(to - v) < 0.4f ? to : v;
}

static void enter(int place) {
    if (place == frame_place) return;
    frame_place = place;
    place_ms = g_ms;
    fw = 0;                                       // do not fly in from another screen
    scroll = scroll_to = 0;
    follow = true;
    pressed = 0;
}

static void frame_move(int x, int y, int w, int h) {
    if (fw == 0) { fx = x; fy = y; fw = w; fh = h; return; }
    fx = glide(fx, x, 26); fy = glide(fy, y, 26); fw = glide(fw, w, 26); fh = glide(fh, h, 26);
}

static void frame_draw(void) {
    float k = 0.5f + 0.5f * sinf(g_time * 3.6f);  // the slow shine of the console's own frame
    SDL_Color c = { (Uint8)(10 + 70 * k), (Uint8)(185 + 40 * k), (Uint8)(230 + 20 * k), 255 }, g = C_Blue;
    int x = (int)lroundf(fx), y = (int)lroundf(fy), w = (int)lroundf(fw), h = (int)lroundf(fh);
    g.a = (Uint8)(60 + 50 * k);
    // the glow only outside, so what is inside keeps its colour
    SDL_Rect sides[4] = { { x - 24, y - 24, w + 48, 20 }, { x - 24, y + h + 4, w + 48, 20 }, { x - 24, y - 4, 20, h + 8 }, { x + w + 4, y - 4, 20, h + 8 } };
    for (int i = 0; i < 4; i++) {
        SDL_RenderSetClipRect(canvas, &sides[i]);
        stretch(shape(S_Glow, 8, 16), x - 20, y - 20, w + 40, h + 40, g);
    }
    SDL_RenderSetClipRect(canvas, NULL);
    stretch(shape(S_Ring, 9, 4), x - 5, y - 5, w + 10, h + 10, c);
}

// --- parts of every screen ---------------------------------------------------------------

bool ui_frame_begin(void) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev))
        if (ev.type == SDL_QUIT) return false;
    frame_no++;
    uint32_t now = SDL_GetTicks();
    g_dt = (now - g_ms) / 1000.0f;
    if (g_dt > 0.1f) g_dt = 0.1f;
    g_ms = now;
    g_time = now / 1000.0f;
    n_hits = 0;
    SDL_SetRenderDrawColor(canvas, C_Back.r, C_Back.g, C_Back.b, 255);
    SDL_RenderClear(canvas);
    return true;
}

void ui_frame_end(void) {
    // a new screen comes in softly
    float t = (g_ms - place_ms) / 160.0f;
    if (t < 1) fill(0, 0, SCREEN_W, SCREEN_H, (SDL_Color){ C_Back.r, C_Back.g, C_Back.b, (Uint8)(230 * (1 - t) * (1 - t)) });
    SDL_RenderPresent(canvas);
}

static SDL_Color tone_color(Tone t) { return t == Tone_Good ? C_Good : t == Tone_Warn ? C_Warn : t == Tone_Bad ? C_Bad : t == Tone_Info ? C_Info : C_Dim; }

static void top(const char *title, const char *right, Tone tone) {
    if (t_on) { SDL_Rect r = { 54, 19, 50, 50 }; SDL_RenderCopy(canvas, t_on, NULL, &r); }
    int w = textm(122, 44, F_Title, C_Ink, 0, fit(F_Title, title, 620));
    if (right) textm(SCREEN_W - 54, 44, F_Text, tone_color(tone), 2, fit(F_Text, right, SCREEN_W - 54 - 122 - w - 40));
    fill(30, 87, SCREEN_W - 60, 1, C_Edge);
}

// the buttons at the bottom right; a line of help or a message at the left
static void bottom(const UiButton *b, const char *msg, Tone tone) {
    fill(30, SCREEN_H - 72, SCREEN_W - 60, 1, C_Edge);
    int n = 0, x = SCREEN_W - 54, y = SCREEN_H - 36;
    while (b && b[n].button) n++;
    for (int i = n - 1; i >= 0; i--) {
        int w = text_w(F_Text, b[i].label), x0 = x - w - 37;
        if (pressed == Hit_Button + b[i].button) box(x0 - 14, y - 26, w + 65, 52, 10, (SDL_Color){ 255, 255, 255, 24 });
        textm(x, y, F_Text, C_Ink, 2, b[i].label);
        box(x0, y - 14, 28, 28, 14, C_Ink);
        char s[2] = { b[i].button, 0 };
        textm(x0 + 14, y, F_Small, C_Back, 1, s);
        hit(Hit_Button + b[i].button, x0 - 14, y - 34, w + 65, 68);
        x = x0 - 32;
    }
    if (msg) textm(54, y, F_Text, tone_color(tone), 0, fit(F_Text, msg, x - 54));
}

static void playtime(char *out, size_t size, int minutes) {
    if (minutes >= 60) snprintf(out, size, tr(T_Playtime), minutes / 60);
    else snprintf(out, size, tr(T_PlaytimeMin), minutes);
}

// --- start screen --------------------------------------------------------------------------

void ui_home(const UiHome *m) {
    enter(0);
    if (t_on) { SDL_Rect r = { 54, 26, 58, 58 }; SDL_RenderCopy(canvas, t_on, NULL, &r); }
    textm(128, 55, F_Name, C_Ink, 0, "DockView Go");
    if (m->clock) textm(SCREEN_W - 58, 55, F_Row, C_Ink, 2, m->clock);

    const int X = 84, W = 205, H = 250, STEP = 226, Y = 180;
    frame_move(X + m->sel * STEP, Y, W, H);
    for (int i = 0; i < Page_Count; i++) {
        int x = X + i * STEP;
        box(x, Y, W, H, 6, C_Tile);
        if (pressed == Hit_Tile + i) box(x, Y, W, H, 6, (SDL_Color){ 255, 255, 255, 18 });
        symbol(i, true, x + (W - 104) / 2, Y + 32, C_Grey);
        textm(x + W / 2, Y + 170, F_Row, C_Ink, 1, fit(F_Row, tr(T_Status + i), W - 16));
        textm(x + W / 2, Y + 202, F_Small, C_Dim, 1, fit(F_Small, m->under[i], W - 24));
        if (m->mark == i) box(x + W - 26, Y + 14, 12, 12, 6, C_Blue);
        hit(Hit_Tile + i, x, Y, W, H);
    }
    textm(X + m->sel * STEP + W / 2, Y - 33, F_Name, C_Blue, 1, tr(T_Status + m->sel));
    frame_draw();

    // the last game, or what to do first
    const int py = 484;
    box(X, py, SCREEN_W - 2 * X, 116, 58, C_Tile);
    if (m->lead) {
        symbol(Page_Account, false, X + 48, py + 40, C_Blue);
        textm(X + 108, py + 40, F_Small, C_Blue, 0, m->lead);
        textm(X + 108, py + 74, F_Name, C_Ink, 0, fit(F_Name, m->line, 940));
    } else if (m->game.name) {
        char t[64];
        picture(t_pic[0], X + 40, py + 16, 84, 255);
        textm(X + 146, py + 40, F_Small, C_Dim, 0, tr(T_LastGame));
        int w = textm(X + 146, py + 74, F_Name, C_Ink, 0, fit(F_Name, m->game.name, 680));
        playtime(t, sizeof(t), m->game.minutes);
        if (m->game.minutes > 0) textm(X + 146 + w + 18, py + 76, F_Text, C_Dim, 0, t);
    } else textm(SCREEN_W / 2, py + 58, F_Row, C_Dim, 1, tr(T_NoGame));

    bottom(m->buttons, m->msg, m->tone);
}

// --- pages ---------------------------------------------------------------------------------

#define PX 436                                     // left edge of the right side
#define PW 774

// What friends see, as the settings are now. The words are the ones the module sends, so they stay English.
static void card(int y, const UiPage *m) {
    const UiGame *g = &m->game;
    const bool *set = m->set, on = set[Set_Enabled], name = set[Set_GameName];
    box(PX, y, PW, 176, 18, C_Card);
    if (!on) { textm(PX + PW / 2, y + 88, F_Row, C_Dim, 1, tr(T_StatusOffCard)); return; }
    if (!g->name) { textm(PX + PW / 2, y + 88, F_Row, C_Dim, 1, tr(T_NoGame)); return; }
    int x = PX + 22;
    if (set[Set_Icon] && name) { picture(t_pic[0], x, y + 22, 132, 255); x += 154; }
    else x += 8;
    char state[160], time[32];
    int n = snprintf(state, sizeof(state), "%s", name ? "on Nintendo Switch" : "Playing a game");
    if (name && g->homebrew && set[Set_HbTag]) n += snprintf(state + n, sizeof(state) - n, " (homebrew)");
    if (set[Set_Dock]) n += snprintf(state + n, sizeof(state) - n, " \xC2\xB7 %s", g->docked ? "Docked" : "Handheld");
    if (set[Set_Playtime] && name && g->minutes > 0)
        snprintf(state + n, sizeof(state) - n, g->minutes >= 60 ? " \xC2\xB7 %d h total" : " \xC2\xB7 %d min total", g->minutes >= 60 ? g->minutes / 60 : g->minutes);
    int w = PX + PW - 22 - x, lines = set[Set_Timer] ? 3 : 2, ly = y + 88 - (lines - 1) * 17;
    textm(x, ly, F_Name, C_Ink, 0, fit(F_Name, name ? g->name : "Nintendo Switch", w));
    textm(x, ly + 35, F_Text, C_Text, 0, fit(F_Text, state, w));
    if (set[Set_Timer]) {
        snprintf(time, sizeof(time), "%d:%02d:%02d", g->elapsed / 3600, g->elapsed / 60 % 60, g->elapsed % 60);
        textm(x, ly + 68, F_Text, C_Timer, 0, time);
    }
}

// The part above the rows. Returns where the rows begin.
static int page_head(const UiPage *m) {
    switch (m->page) {
    case Page_Status:
    case Page_Show:
        textm(PX, 117, F_Small, C_Dim, 0, tr(T_Preview));
        card(137, m);
        return 329;
    case Page_Icons:
        textm(PX, 130, F_Small, C_Dim, 0, tr(T_IconsOnDiscord));
        if (!m->strip) {
            box(PX, 153, PW, 150, 18, C_Card);
            textm(PX + PW / 2, 228, F_Row, C_Dim, 1, tr(T_IconsNone));
        }
        for (int i = 0; i < m->strip; i++) picture(t_pic[1 + i], PX + i * 168, 153, 150, 255);
        if (m->strip_more > 0) {
            char s[16];
            snprintf(s, sizeof(s), "+%d", m->strip_more);
            textm(PX + PW, 228, F_Name, C_Dim, 2, s);
        }
        return 333;
    case Page_Account:
        box(PX, 116, PW, 150, 18, C_Card);
        box(PX + 28, 141, 100, 100, 50, (SDL_Color){ 58, 62, 77, 255 });
        if (m->user) {
            size_t n = 1;                           // the first letter, like Discord does without a picture
            while (((unsigned char)m->user[n] & 0xC0) == 0x80) n++;
            char s[8] = "";
            if (n < sizeof(s)) { memcpy(s, m->user, n); s[n] = 0; }
            textm(PX + 78, 191, F_Big, C_Ink, 1, s);
            textm(PX + 156, 171, F_Small, C_Dim, 0, tr(T_LoggedInAs));
            textm(PX + 156, 206, F_Title, C_Ink, 0, fit(F_Title, m->user, PW - 190));
        } else {
            symbol(Page_Account, false, PX + 60, 173, C_Grey);
            textm(PX + 156, 191, F_Name, C_Ink, 0, tr(T_NoLogin));
        }
        return 296;
    default:
        box(PX, 116, PW, 150, 18, C_Card);
        if (t_half) { SDL_Rect r = { PX + 26, 137, 108, 108 }; SDL_RenderCopy(canvas, t_half, NULL, &r); }
        textm(PX + 156, 157, F_Name, C_Ink, 0, "DockView Go " GO_VERSION);
        textm(PX + 156, 194, F_Text, C_Text, 0, tr(T_MadeBy));
        textm(PX + 156, 226, F_Text, C_Dim, 0, "github.com/" GITHUB_REPO);
        return 296;
    }
}

void ui_page(const UiPage *m) {
    static int last_sel;
    if (frame_place != 10 + m->page) last_sel = -1;
    enter(10 + m->page);
    top("DockView Go", m->state, m->state_tone);
    fill(0, 88, 380, SCREEN_H - 160, C_Side);

    // the list on the left
    for (int i = 0; i < Page_Count; i++) {
        int y = 116 + i * 66;
        bool here = i == (int)m->page;
        if (here) { fill(44, y, 310, 66, (SDL_Color){ 255, 255, 255, 13 }); fill(44, y, 4, 66, C_Blue); }
        if (pressed == Hit_List + i) fill(44, y, 310, 66, (SDL_Color){ 255, 255, 255, 18 });
        symbol(i, false, 64, y + 15, C_Grey);
        textm(118, y + 33, F_Row, here ? C_Ink : C_Text, 0, fit(F_Row, tr(T_Status + i), 226));
        hit(Hit_List + i, 44, y, 310, 66);
    }

    const int y0 = page_head(m), bottom_y = SCREEN_H - 72, H = m->page == Page_Show ? 55 : 66;
    int room = bottom_y - y0 - 14, all = m->n * H;
    if (all > room) room -= room % H;               // whole rows, so none is cut at the top when scrolled to the end
    scroll_max = all > room ? all - room : 0;
    if (m->sel != last_sel) { follow = true; last_sel = m->sel; }
    if (follow && !dragging) {
        int a = m->sel * H - H / 2, b = (m->sel + 1) * H + H / 2 - room;      // a bit of the next row stays in sight
        if (scroll_to > a) scroll_to = a;
        if (scroll_to < b) scroll_to = b;
    }
    if (scroll_to > scroll_max) scroll_to = scroll_max;
    if (scroll_to < 0) scroll_to = 0;
    scroll = glide(scroll, scroll_to, 20);
    const int sc = (int)lroundf(scroll);

    if (m->in_list) frame_move(44, 116 + m->page * 66, 310, 66);
    else frame_move(PX, y0 + m->sel * H - (int)lroundf(scroll_to), PW, H);

    SDL_Rect clip = { PX - 40, y0 - 8, PW + 80, bottom_y - y0 + 8 };
    if (scroll_max > 0) SDL_RenderSetClipRect(canvas, &clip);
    for (int i = 0; i < m->n; i++) {
        int y = y0 + i * H - sc;
        if (y + H < y0 - 8 || y > bottom_y) continue;
        const UiRow *r = &m->rows[i];
        if (i == m->sel && !m->in_list) box(PX, y, PW, H, 5, C_Sel);
        if (pressed == Hit_Row + i) box(PX, y, PW, H, 5, (SDL_Color){ 255, 255, 255, 18 });
        fill(PX, y, PW, 1, C_Line);
        if (i == m->n - 1) fill(PX, y + H, PW, 1, C_Line);
        int vw = r->value ? textm(PX + PW - 18, y + H / 2, F_Text, r->lit ? C_Blue : C_Dim, 2, fit(F_Text, r->value, 330)) : 0;
        textm(PX + 18, y + H / 2, F_Row, C_Ink, 0, fit(F_Row, r->label, PW - 60 - vw));
        int ty = y < y0 ? y0 : y, tb = y + H > bottom_y ? bottom_y : y + H;
        if (tb > ty) hit(Hit_Row + i, PX, ty, PW, tb - ty);
    }
    SDL_RenderSetClipRect(canvas, NULL);
    if (scroll_max > 0) {
        int track = room, len = track * room / all, at = (int)((track - len) * scroll / scroll_max);
        box(PX + PW + 22, y0 + at, 6, len, 3, (SDL_Color){ 255, 255, 255, 70 });
    }
    if (m->note && scroll_max <= 0) para(PX + 18, y0 + all + 20, PW - 36, F_Text, C_Dim, m->note);
    frame_draw();

    const char *help = m->msg ? m->msg : !m->in_list && m->sel < m->n ? m->rows[m->sel].help : NULL;
    bottom(m->buttons, help, m->msg ? m->tone : Tone_Normal);
}

// --- the phone screens and text pages --------------------------------------------------------

void ui_scan(const UiScan *m) {
    enter(30);
    top(m->title, m->step, Tone_Normal);
    const int X = 120, Y = 156, S = 400;
    SDL_Color g = C_Blue;
    g.a = 50;
    stretch(shape(S_Glow, 24, 40), X - 40, Y - 40, S + 80, S + 80, g);
    box(X, Y, S, S, 24, (SDL_Color){ 255, 255, 255, 255 });
    if (m->qr && m->qr_size > 0) {
        int mod = (S - 32) / (m->qr_size + 2), off = (S - mod * m->qr_size) / 2;
        for (int y = 0; y < m->qr_size; y++)
            for (int x = 0; x < m->qr_size; x++)
                if (m->qr[y * m->qr_size + x]) fill(X + off + x * mod, Y + off + y * mod, mod, mod, C_Back);
    }
    const int x = 600, w = SCREEN_W - x - 70;
    int y = 160;
    text(x, y, F_Big, C_Ink, 0, fit(F_Big, m->head, w));
    y += 68;
    y += para(x, y, w, F_Row, C_Dim, m->text) + 36;
    y += para(x, y, w, F_Row, C_Text, m->or_text) + 4;
    int font = m->small_code ? F_Title : F_Code;
    text(x, y, font, C_Blue, 0, fit(font, m->code, w));
    y += m->small_code ? 78 : 108;
    // three dots that take turns
    for (int i = 0; i < 3; i++) {
        float k = 0.5f + 0.5f * sinf(g_time * 5 - i * 0.9f);
        box(x + i * 18, y + 9, 10, 10, 5, (SDL_Color){ C_Blue.r, C_Blue.g, C_Blue.b, (Uint8)(70 + 185 * k) });
    }
    textm(x + 66, y + 14, F_Row, C_Text, 0, fit(F_Row, m->wait, w - 66));
    bottom(m->buttons, NULL, Tone_Normal);
}

void ui_lines(const char *title, const UiLine *line, int n, bool newest, int done, int total, const UiButton *buttons) {
    enter(31);
    char count[32] = "";
    if (total > 0) snprintf(count, sizeof(count), "%d / %d", done, total);
    top(title, count, Tone_Normal);
    const int x = 64, wide = SCREEN_W - 2 * 64, end = SCREEN_H - 84;
    int y = 106, first = 0;
    if (total > 0) {
        const int long_ = (SCREEN_W - 108) * done / total;
        box(54, y, SCREEN_W - 108, 8, 4, C_Tile);
        if (long_ >= 8) box(54, y, long_, 8, 4, C_Blue);
        y += 26;
    }
    if (newest) {
        int room = end - y;
        for (first = n; first > 0; first--) {
            room -= para_do(false, 0, 0, wide - 24 * line[first - 1].dot, F_Small, C_Text, line[first - 1].text);
            if (room < 0) break;
        }
    }
    for (int i = first; i < n; i++) {
        const int in = line[i].dot ? 24 : 0;
        const SDL_Color c = line[i].tone == Tone_Normal ? C_Text : tone_color(line[i].tone);
        if (y + para_do(false, 0, 0, wide - in, F_Small, c, line[i].text) > end) break;
        if (line[i].dot) box(x + 2, y + 9, 10, 10, 5, c);
        y += para(x + in, y, wide - in, F_Small, line[i].dot && line[i].tone == Tone_Good ? C_Text : c, line[i].text);
    }
    bottom(buttons, NULL, Tone_Normal);
}

void ui_screenshot(const char *path) {
    static Uint32 px[SCREEN_W * SCREEN_H];
    if (SDL_RenderReadPixels(canvas, NULL, SDL_PIXELFORMAT_ARGB8888, px, SCREEN_W * 4)) return;
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormatFrom(px, SCREEN_W, SCREEN_H, 32, SCREEN_W * 4, SDL_PIXELFORMAT_ARGB8888);
    SDL_SaveBMP(s, path);
    SDL_FreeSurface(s);
}

void ui_exit(void) {
    for (size_t i = 0; i < sizeof(words) / sizeof(*words); i++) word_drop(&words[i]);
    for (int i = 0; i < F_Count; i++) if (g_font[i]) TTF_CloseFont(g_font[i]);
    if (TTF_WasInit()) TTF_Quit();
    IMG_Quit();
    if (canvas) SDL_DestroyRenderer(canvas);         // takes its pictures with it
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
#ifdef __SWITCH__
    plExit();
#endif
}
