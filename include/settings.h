// What the user can switch on and off, kept as "key=1" lines in SETTINGS_PATH.
//
// One table, so a new setting is a single line here. The app and the overlay write the file, the module reads it.
#pragma once
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "config.h"

//  name          key in the file     at first  English                      Japanese
#define GO_SETTINGS(X) \
    X(Enabled,      "enabled",         1, "Show my status",             "ステータスを表示") \
    X(GameName,     "show_game_name",  1, "Game name",                  "ゲーム名") \
    X(Icon,         "show_icon",       1, "Game icon",                  "ゲームのアイコン") \
    X(Timer,        "show_timer",      1, "Playing time",               "プレイ中の時間") \
    X(Dock,         "dock_mode",       1, "Docked or handheld",         "TVか携帯か") \
    X(Playtime,     "total_playtime",  1, "Total playtime",             "合計プレイ時間") \
    X(Paused,       "paused",          1, "Paused games",               "一時停止中のゲーム") \
    X(PausedTime,   "paused_time",     1, "Time on paused games",       "一時停止までの時間") \
    X(Screens,      "system_screens",  1, "HOME Menu, eShop, Album",    "HOMEメニューなど") \
    X(HbTag,        "homebrew_tag",    1, "Homebrew label",             "homebrewの表示") \
    X(BatterySaver, "battery_saver",   0, "Battery saver",              "バッテリーを節約")

typedef enum {
#define X(name, key, first, en, ja) Set_##name,
    GO_SETTINGS(X)
#undef X
    Set_Count
} Setting;

// lang: 0 English, 1 Japanese
static inline const char *setting_label(int s, int lang) {
    static const char *const label[Set_Count][2] = {
#define X(name, key, first, en, ja) { en, ja },
        GO_SETTINGS(X)
#undef X
    };
    return label[s][lang == 1];
}

static inline const char *setting_key(int s) {
    static const char *const key[Set_Count] = {
#define X(name, k, first, en, ja) k,
        GO_SETTINGS(X)
#undef X
    };
    return key[s];
}

typedef struct {
    bool on[Set_Count];
    int lang;                // -1: the user has not chosen one, so follow the console
} Settings;

static inline Settings settings_first(void) {
    Settings s = { {
#define X(name, key, first, en, ja) first,
        GO_SETTINGS(X)
#undef X
    }, -1 };
    return s;
}

static inline Settings settings_read(void) {
    Settings s = settings_first();
    FILE *f = fopen(SETTINGS_PATH, "r");
    char row[96];
    while (f && fgets(row, sizeof(row), f)) {
        char *is = strchr(row, '=');
        if (row[0] == '#' || !is) continue;
        *is = 0;
        row[strcspn(row, " \t")] = 0;
        const int value = atoi(is + 1);
        if (!strcmp(row, "language")) s.lang = value;
        for (int i = 0; i < Set_Count; i++) if (!strcmp(row, setting_key(i))) s.on[i] = value != 0;
    }
    if (f) fclose(f);
    return s;
}

static inline bool settings_write(const Settings *s) {
    // the whole file in one go: the module may read it at any moment
    char all[768];
    size_t n = (size_t)snprintf(all, sizeof(all), "# DockView Go. The app and the overlay change this file.\n");
    for (int i = 0; i < Set_Count; i++) n += (size_t)snprintf(all + n, sizeof(all) - n, "%s=%d\n", setting_key(i), s->on[i]);
    if (s->lang >= 0) n += (size_t)snprintf(all + n, sizeof(all) - n, "language=%d\n", s->lang);
    mkdir("sdmc:/config", 0777);
    mkdir(GO_DIR, 0777);
    FILE *f = fopen(SETTINGS_PATH, "w");
    if (!f) return false;
    bool ok = fwrite(all, 1, n, f) == n;
    return fclose(f) == 0 && ok;
}
