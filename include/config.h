// Shared by the module, the app and the overlay.
#pragma once

#define GO_VERSION "0.1.0"

// Program id of the background module (atmosphere/contents/<id>/). Its own, next to DockView's ...D0CC.
#define SYSMODULE_TID 0x420000000000D0CDULL
// Other Discord modules use this one. Only looked at, never changed:
// with both running, Discord shows the game twice.
#define OTHER_TID 0x3120000000000092ULL

// The application at discord.com/developers (Social SDK and "Public Client" turned on). Not a secret.
#define DISCORD_CLIENT_ID "1585396236863938602"
#ifndef DISCORD_API                              // the tests use their own
#define DISCORD_API "https://discord.com/api/v10"
#endif
#define GO_AGENT "game-activity/1.0"

#define GITHUB_REPO "MelodiKnight/DockView-Go"   // where the app looks for updates

#define GO_DIR       "sdmc:/config/dockview-go"
#define TOKEN_PATH   GO_DIR "/login"
#define USER_PATH    GO_DIR "/user"
#define STATUS_PATH  GO_DIR "/status"
#define SESSIONS_PATH GO_DIR "/sessions"
#define SETTINGS_PATH GO_DIR "/settings.ini"
#define ICONS_PATH   GO_DIR "/icons.json"
#define HOOK_PATH    GO_DIR "/webhook.txt"
#define CERTS_PATH   GO_DIR "/certs.pem"
#define LOG_PATH     GO_DIR "/log.txt"
