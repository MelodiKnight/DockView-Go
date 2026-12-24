// One question to Discord and its answer. Used by the app (login, test) and the module (status).
#pragma once
#include "web.h"

typedef struct {
    long http;                 // 0 = no answer, then `why` says why
    char *body;
    size_t len;
    json_object *json;
    char why[200];
} Reply;

typedef enum { As_Form, As_Json } Kind;

#define REPLY_MOST (64 * 1024)

static size_t reply_grow(char *part, size_t size, size_t n, void *arg) {
    Reply *r = (Reply *)arg;
    n *= size;
    char *bigger = r->len + n < REPLY_MOST ? (char *)realloc(r->body, r->len + n + 1) : NULL;
    if (!bigger) return 0;
    memcpy(bigger + r->len, part, n);
    r->body = bigger;
    r->len += n;
    r->body[r->len] = 0;
    return n;
}

// Every answer says what time it is. The clock of a modded console is often wrong, so the module needs that.
static long long discord_time;               // of the last answer; 0 = none yet

static size_t reply_head(char *row, size_t size, size_t n, void *arg) {
    char date[48];
    (void)arg;
    n *= size;
    if (n > 6 && n < sizeof(date) + 5 && !strncasecmp(row, "date:", 5)) {
        memcpy(date, row + 5, n - 5);
        date[n - 5] = 0;
        date[strcspn(date, "\r\n")] = 0;
        const long long t = curl_getdate(date, NULL);
        if (t > 0) discord_time = t;
    }
    return n;
}

// data NULL: only read. token NULL: not logged in. seconds: how long it may take.
static Reply ask(const char *path, Kind kind, const char *data, const char *token, long seconds) {
    Reply r;
    memset(&r, 0, sizeof(r));
    char url[160];
    snprintf(url, sizeof(url), "%s%s", DISCORD_API, path);
    CURL *c = web_open(url);
    const size_t line_size = token ? strlen(token) + 24 : 1;
    char *line = (char *)malloc(line_size);
    if (!c || !line) {
        snprintf(r.why, sizeof(r.why), "out of memory");
        if (c) curl_easy_cleanup(c);
        free(line);
        return r;
    }
    struct curl_slist *head = curl_slist_append(NULL, "Accept: application/json");
    if (data) {
        head = curl_slist_append(head, kind == As_Json ? "Content-Type: application/json" : "Content-Type: application/x-www-form-urlencoded");
        curl_easy_setopt(c, CURLOPT_POSTFIELDS, data);
    }
    if (token) {
        snprintf(line, line_size, "Authorization: Bearer %s", token);
        head = curl_slist_append(head, line);
    }
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, head);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, seconds);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, seconds > 8 ? 8L : seconds);
    curl_easy_setopt(c, CURLOPT_HEADERFUNCTION, reply_head);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, reply_grow);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &r);
    const CURLcode rc = curl_easy_perform(c);
    if (rc == CURLE_OK) curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &r.http);
    else snprintf(r.why, sizeof(r.why), "%s%s", curl_easy_strerror(rc),
                  rc == CURLE_SSL_CONNECT_ERROR || rc == CURLE_PEER_FAILED_VERIFICATION ? ". Is the console's date right?" : "");
    curl_slist_free_all(head);
    curl_easy_cleanup(c);
    memset(line, 0, line_size);
    free(line);
    if (r.http && r.body) r.json = json_tokener_parse(r.body);
    if (r.http && (r.http < 200 || r.http > 299)) snprintf(r.why, sizeof(r.why), "HTTP %ld", r.http);
    return r;
}

static inline bool good(const Reply *r) { return r->http >= 200 && r->http <= 299; }

static void reply_free(Reply *r) {
    if (r->json) json_object_put(r->json);
    if (r->body) memset(r->body, 0, r->len);       // tokens
    free(r->body);
    memset(r, 0, sizeof(*r));
}

// A text or number in the answer; "" when it is not there. inside: the object it is in, or NULL.
static inline const char *field(const Reply *r, const char *inside, const char *name) {
    json_object *o = r->json, *v = NULL;
    if (!o || !json_object_is_type(o, json_type_object)) return "";
    if (inside && (!json_object_object_get_ex(o, inside, &o) || !json_object_is_type(o, json_type_object))) return "";
    if (!json_object_object_get_ex(o, name, &v) || !v) return "";
    return json_object_get_string(v);
}
