// DockView Go app - what is on the screen (SDL2), English / Japanese.
//
// Knows nothing about the console: on a PC the same code draws the pictures of tools/preview.c.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "settings.h"

typedef enum { Lang_En, Lang_Ja } Lang;
typedef enum { Tone_Normal, Tone_Good, Tone_Warn, Tone_Bad, Tone_Info } Tone;

// The five tiles, and the pages they open.
typedef enum { Page_Status, Page_Show, Page_Icons, Page_Account, Page_Help, Page_Count } Page;

typedef enum {
    T_Status, T_Show, T_Icons, T_Account, T_Help,        // the same order as Page
    T_On, T_Off, T_OK, T_Back, T_Close, T_Cancel, T_Stop, T_TurnOn, T_TurnOff, T_Start,
    T_Connected, T_NoLogin, T_NoInternet, T_NotRunning, T_Unsure,
    T_OnOf, T_IconsSent, T_NoLink, T_NewVersion,
    T_LastGame, T_NoGame, T_Playtime, T_PlaytimeMin, T_StartHere, T_StartHereHow,
    T_Preview, T_StatusRow, T_StatusOffCard, T_StatusNote, T_StatusNotShowing,
    T_IconsOnDiscord, T_IconsNone, T_SendNew, T_SendAll, T_Link, T_LinkSaved, T_LinkMissing,
    T_Login, T_Logout, T_LoggedInAs, T_Language, T_LanguageName,
    T_Test, T_Log, T_Update, T_UpdateTo, T_MadeBy,
    T_HelpStart, T_HelpSendNew, T_HelpSendAll, T_HelpLink, T_HelpLogin, T_HelpLogout, T_HelpLanguage, T_HelpTest, T_HelpLog, T_HelpUpdate,
    T_LoginTitle, T_LoginStep, T_LoginHead, T_LoginText, T_LoginOr, T_LoginWait,
    T_LinkTitle, T_LinkHead, T_LinkText, T_LinkOr, T_LinkWait, T_LinkKeep,
    T_IconsTitle, T_LogTitle, T_TestTitle, T_UpdateTitle,
    T_MsgSaved, T_MsgOn, T_MsgOff, T_MsgLoggedOut, T_MsgNoWifi, T_MsgLoginOk, T_MsgLoginNext, T_MsgLoginFail,
    T_MsgLinkSaved, T_MsgLinkFail, T_MsgStarted, T_MsgStartFail,
    T_Count
} TextId;

bool ui_init(Lang lang);
void ui_exit(void);
void ui_set_lang(Lang lang);
Lang ui_lang(void);
const char *tr(TextId id);
const char *tr_setting(int setting);
const char *tr_setting_help(int setting);

bool ui_frame_begin(void);                 // false = window closed (PC)
void ui_frame_end(void);

// --- the game in the preview ---
#define UI_STRIP 4                         // icons shown on the Icons page
// A picture (JPEG or PNG) for the last game (slot 0) or the Icons page (slots 1 to UI_STRIP). NULL removes it.
void ui_picture(int slot, const void *data, size_t size);

typedef struct {
    const char *name;                      // NULL = no game yet
    int minutes;                           // total playtime
    bool docked, homebrew;
    int elapsed;                           // seconds, for the running clock in the preview
} UiGame;

// --- screens ---
typedef struct { char button; const char *label; } UiButton;     // 'A', 'B', 'X', 'Y', '+', '-'; 0 ends the list

typedef struct {
    int sel;
    const char *under[Page_Count];         // the small line on each tile
    int mark;                              // a tile with a blue dot (something to do), or -1
    UiGame game;
    const char *lead, *line;               // instead of the last game, when set
    const char *clock;
    const char *msg; Tone tone;
    const UiButton *buttons;
} UiHome;

typedef struct {
    const char *label;
    const char *value;                     // on the right, or NULL
    bool lit;                              // value in blue
    const char *help;                      // at the bottom while selected
} UiRow;

typedef struct {
    Page page;
    bool in_list;                          // the list on the left has the focus
    int sel;
    const UiRow *rows; int n;
    const char *state; Tone state_tone;    // top right
    UiGame game;
    const bool *set;                       // settings, for the preview
    const char *user;                      // NULL = not logged in
    int strip, strip_more;                 // icons on the Icons page, and how many more there are
    const char *note;                      // under the rows
    const char *msg; Tone tone;
    const UiButton *buttons;
} UiPage;

typedef struct {
    const char *title, *step, *head, *text, *or_text, *code, *wait;
    bool small_code;                       // an address instead of a short code
    const uint8_t *qr; int qr_size;        // size*size bytes, nonzero = dark
    const UiButton *buttons;
} UiScan;

void ui_home(const UiHome *m);
void ui_page(const UiPage *m);
void ui_scan(const UiScan *m);
// Pages with lines of text: tests, sending icons, updates, what is wrong. Long lines wrap.
#define UI_LINES 32
#define UI_TEXT 200
typedef struct { Tone tone; bool dot; char text[UI_TEXT]; } UiLine;     // dot: a coloured point in front
// newest: when there are too many lines, the last ones stay in sight, not the first. total 0 = no bar.
void ui_lines(const char *title, const UiLine *line, int n, bool newest, int done, int total, const UiButton *buttons);

// --- touch ---
// Call once per frame. Returns what was tapped (on release), or 0.
enum { Hit_None = 0, Hit_Tile = 100, Hit_List = 200, Hit_Row = 300, Hit_Button = 400 };   // + index, or + the button's character
int ui_touch(bool down, int x, int y);

void ui_screenshot(const char *path);      // the current frame as a BMP (PC)
