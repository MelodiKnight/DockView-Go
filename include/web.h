// Shared by the module and the app: connections that check who answers, and the user's webhook for icons.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <curl/curl.h>
#include <json-c/json.h>
#include <json-c/json_util.h>
#include "config.h"
#include "certs.h"

#ifndef GO_PROTOCOLS
#define GO_PROTOCOLS CURLPROTO_HTTPS
#endif

// The console does not know every certificate authority, so the few we need are written next to our settings.
static inline void web_prepare(void) {
    mkdir("sdmc:/config", 0777); mkdir(GO_DIR, 0777);
    const size_t n = sizeof(CERTS) - 1;
    bool same = false;
    FILE *f = fopen(CERTS_PATH, "rb");
    if (f) {
        size_t i = 0;
        int c;
        while ((c = fgetc(f)) != EOF && i < n && c == (unsigned char)CERTS[i]) i++;
        same = i == n && c == EOF;
        fclose(f);
    }
    if (same || !(f = fopen(CERTS_PATH, "wb"))) return;
    fwrite(CERTS, 1, n, f);
    fclose(f);
}

// Every connection starts here. If the certificate is not right, the request fails.
static inline CURL *web_open(const char *url) {
    CURL *c = curl_easy_init();
    if (!c) return NULL;
    curl_easy_setopt(c, CURLOPT_URL, url);
    curl_easy_setopt(c, CURLOPT_USERAGENT, GO_AGENT);
    curl_easy_setopt(c, CURLOPT_CAINFO, CERTS_PATH);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(c, CURLOPT_PROTOCOLS, (long)GO_PROTOCOLS);
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS, (long)GO_PROTOCOLS);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 8L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 20L);
    return c;
}

// --- icons ---
// Discord only takes links to pictures. The console's own icon becomes the profile picture of the user's webhook, like in
// DockView; older ones stay online there. Whoever has the webhook link can post with it, so it is never logged.

typedef struct { char id[32], token[128]; } Hook;

static inline bool hook_parse(const char *s, Hook *h) {
    static const char *const hosts[] = {"https://discord.com/", "https://discordapp.com/", "https://ptb.discord.com/", "https://canary.discord.com/"};
    while (*s == ' ' || *s == '\t' || !strncmp(s, "\xEF\xBB\xBF", 3)) s += *s == ' ' || *s == '\t' ? 1 : 3;
    const char *p = NULL;
    for (size_t i = 0; i < sizeof(hosts) / sizeof(*hosts); i++) if (!strncmp(s, hosts[i], strlen(hosts[i]))) p = s + strlen(hosts[i]);
    if (!p || strncmp(p, "api/", 4)) return false;
    p += 4;
    if (*p == 'v') { p++; while (*p >= '0' && *p <= '9') p++; if (*p++ != '/') return false; }
    if (strncmp(p, "webhooks/", 9)) return false;
    p += 9;
    size_t a = strspn(p, "0123456789");
    if (a < 5 || a > 25 || p[a] != '/') return false;
    const char *t = p + a + 1;
    size_t b = strspn(t, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-");
    if (b < 20 || b > 120) return false;
    const char *end = t + b;
    if (*end == '/') end++;
    if (end[strspn(end, " \t\r\n")]) return false;
    memcpy(h->id, p, a); h->id[a] = 0;
    memcpy(h->token, t, b); h->token[b] = 0;
    return true;
}

static inline bool hook_load(Hook *h) {
    char line[300] = "";
    FILE *f = fopen(HOOK_PATH, "r");
    if (!f) return false;
    size_t n = fread(line, 1, sizeof(line) - 1, f);
    fclose(f);
    line[n] = 0;
    return hook_parse(line, h);
}

// {"hook": webhook id, "<program id>": "<fingerprint of the icon> <name of the picture>"}
static inline json_object *icons_load(const Hook *h) {
    json_object *o = json_object_from_file(ICONS_PATH), *id;
    if (o && json_object_is_type(o, json_type_object) && json_object_object_get_ex(o, "hook", &id) && !strcmp(json_object_get_string(id), h->id)) return o;
    if (o) json_object_put(o);
    o = json_object_new_object();
    json_object_object_add(o, "hook", json_object_new_string(h->id));
    return o;
}

static inline bool icon_known(const Hook *h, const char *app, const char *print, char *url, size_t size) {
    json_object *o = icons_load(h), *v;
    const char *s = json_object_object_get_ex(o, app, &v) ? json_object_get_string(v) : NULL;
    size_t n = strlen(print);
    bool ok = s && !strncmp(s, print, n) && s[n] == ' ';
    if (ok) snprintf(url, size, "https://cdn.discordapp.com/avatars/%s/%s.png?size=512", h->id, s + n + 1);
    json_object_put(o);
    return ok;
}

static inline void icon_save(const Hook *h, const char *app, const char *print, const char *name) {
    json_object *o = icons_load(h);
    char v[160];
    snprintf(v, sizeof(v), "%s %s", print, name);
    json_object_object_add(o, app, json_object_new_string(v));
    json_object_to_file_ext(ICONS_PATH, o, JSON_C_TO_STRING_PLAIN);
    json_object_put(o);
}

// The request is made while it is sent: the module has too little memory for a second copy of the picture.
typedef struct { const uint8_t *jpeg; size_t len, pos, total; } IconBody;
#define ICON_HEAD "{\"avatar\":\"data:image/jpeg;base64,"
#define ICON_TAIL "\"}"

static inline char icon_byte(const IconBody *b, size_t i) {
    static const char abc[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const size_t head = sizeof(ICON_HEAD) - 1, mid = (b->len + 2) / 3 * 4;
    if (i < head) return ICON_HEAD[i];
    i -= head;
    if (i >= mid) return ICON_TAIL[i - mid];
    size_t at = i / 4 * 3, k = i % 4;
    if (at + k > b->len) return '=';
    uint32_t v = (uint32_t)b->jpeg[at] << 16 | (at + 1 < b->len ? b->jpeg[at + 1] << 8 : 0) | (at + 2 < b->len ? b->jpeg[at + 2] : 0);
    return abc[v >> (18 - 6 * k) & 63];
}

static inline void icon_body(IconBody *b, const uint8_t *jpeg, size_t len) {
    b->jpeg = jpeg; b->len = len; b->pos = 0;
    b->total = sizeof(ICON_HEAD) - 1 + (len + 2) / 3 * 4 + sizeof(ICON_TAIL) - 1;
}

static inline size_t icon_read(char *out, size_t size, size_t n, void *arg) {
    IconBody *b = (IconBody *)arg;
    size_t i = 0;
    for (n *= size; i < n && b->pos < b->total; i++) out[i] = icon_byte(b, b->pos++);
    return i;
}

static inline int icon_seek(void *arg, curl_off_t to, int from) {
    IconBody *b = (IconBody *)arg;
    if (from != SEEK_SET || to < 0 || (size_t)to > b->total) return CURL_SEEKFUNC_FAIL;
    b->pos = (size_t)to;
    return CURL_SEEKFUNC_OK;
}

typedef struct { char text[4096]; size_t len; } Answer;
static inline size_t answer_write(char *p, size_t size, size_t n, void *arg) {
    Answer *a = (Answer *)arg;
    size_t all = size * n, fit = sizeof(a->text) - 1 - a->len;
    memcpy(a->text + a->len, p, all < fit ? all : fit);
    a->len += all < fit ? all : fit;
    a->text[a->len] = 0;
    return all;
}

// Sends one icon. name: what Discord calls the picture, at least 81 bytes. Returns the HTTP code; 0 = no connection, see why.
static inline long icon_send(const Hook *h, const uint8_t *jpeg, size_t len, char *name, size_t size, char *why, size_t why_size) {
    char url[256];
    name[0] = why[0] = 0;
    if (len < 4 || jpeg[0] != 0xFF || jpeg[1] != 0xD8) { snprintf(why, why_size, "not a JPEG"); return 0; }
    snprintf(url, sizeof(url), "%s/webhooks/%s/%s", DISCORD_API, h->id, h->token);
    CURL *c = web_open(url);
    Answer *a = (Answer *)calloc(1, sizeof(Answer));
    if (!c || !a) { snprintf(why, why_size, "out of memory"); if (c) curl_easy_cleanup(c); free(a); return 0; }
    IconBody b;
    icon_body(&b, jpeg, len);
    struct curl_slist *head = curl_slist_append(NULL, "Content-Type: application/json");
    head = curl_slist_append(head, "Expect:");
    curl_easy_setopt(c, CURLOPT_POST, 1L);
    curl_easy_setopt(c, CURLOPT_CUSTOMREQUEST, "PATCH");
    curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)b.total);
    curl_easy_setopt(c, CURLOPT_READFUNCTION, icon_read);
    curl_easy_setopt(c, CURLOPT_READDATA, &b);
    curl_easy_setopt(c, CURLOPT_SEEKFUNCTION, icon_seek);
    curl_easy_setopt(c, CURLOPT_SEEKDATA, &b);
    curl_easy_setopt(c, CURLOPT_UPLOAD_BUFFERSIZE, 16384L);
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, head);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 40L);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, answer_write);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, a);
    CURLcode rc = curl_easy_perform(c);
    long code = 0;
    if (rc == CURLE_OK) curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
    else snprintf(why, why_size, "%s", curl_easy_strerror(rc));
    if (code == 200) {
        json_object *o = json_tokener_parse(a->text), *v;
        const char *s = o && json_object_is_type(o, json_type_object) && json_object_object_get_ex(o, "avatar", &v) ? json_object_get_string(v) : NULL;
        size_t n = s ? strlen(s) : 0;
        if (n >= 8 && n <= 80 && n < size && strspn(s, "0123456789abcdefghijklmnopqrstuvwxyz_") == n) memcpy(name, s, n + 1);
        else { snprintf(why, why_size, "strange answer"); code = 0; }
        if (o) json_object_put(o);
    } else if (code) snprintf(why, why_size, code == 429 ? "Discord wants a pause" : code == 401 || code == 404 ? "this webhook doesn't exist (HTTP %ld)" : "HTTP %ld", code);
    curl_slist_free_all(head);
    curl_easy_cleanup(c);
    free(a);
    return code;
}
