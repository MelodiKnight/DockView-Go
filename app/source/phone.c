#include "phone.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include "config.h"
#include "web.h"

#define SEATS 4
typedef struct { int fd; size_t len; time_t since; char buf[4096]; } Seat;
static Seat seats[SEATS];
static int door = -1, wrong;
static char secret[16];

static const char STYLE[] =
    "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>DockView Go</title>"
    "<style>body{background:#0d0e14;color:#f3f5fa;font:18px system-ui,sans-serif;margin:0;padding:32px 22px;max-width:560px;margin:auto}"
    "h1{font-size:26px;font-weight:600}p{color:#c9cede;line-height:1.5}textarea,button{width:100%;box-sizing:border-box;font:inherit;border-radius:12px;padding:16px}"
    "textarea{height:130px;background:#1d1f2a;color:#fff;border:2px solid #3a3e4d}textarea:focus{border-color:#0ab9e6;outline:0}"
    "button{background:#0ab9e6;color:#0b0c12;border:0;font-weight:600;margin-top:14px}.bad{color:#f07a6a}</style>";
static const char FORM_PAGE[] =
    "<h1>Webhook link</h1><p>In Discord, on a server of yours: Server Settings &gt; Integrations &gt; Webhooks &gt; New Webhook &gt; Copy Webhook URL.</p>"
    "<form method=post><textarea name=link autofocus autocomplete=off autocapitalize=off spellcheck=false placeholder='https://discord.com/api/webhooks/...'></textarea>"
    "<button>Send to my Switch</button></form><p>Whoever has this link can post there, so keep it to yourself.</p>";

static void no_wait(int fd) { fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK); }

static void leave(Seat *s) {
    if (s->fd >= 0) close(s->fd);
    memset(s, 0, sizeof(*s));                  // the link was in there
    s->fd = -1;
}

bool phone_open(const uint8_t random[8], char *word, size_t size) {
    static const char abc[] = "abcdefghjkmnpqrstuvwxyz23456789";      // nothing that looks alike
    phone_close();
    for (int i = 0; i < 8; i++) secret[i] = abc[random[i] % (sizeof(abc) - 1)];
    secret[8] = 0;
    for (int i = 0; i < SEATS; i++) { memset(&seats[i], 0, sizeof(seats[i])); seats[i].fd = -1; }
    wrong = 0;
    door = socket(AF_INET, SOCK_STREAM, 0);
    if (door < 0) return false;
    int yes = 1;
    setsockopt(door, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(PHONE_PORT) };
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(door, (struct sockaddr *)&a, sizeof(a)) < 0 || listen(door, SEATS) < 0) { phone_close(); return false; }
    no_wait(door);
    snprintf(word, size, "%s", secret);
    return true;
}

void phone_close(void) {
    if (door < 0) return;
    for (int i = 0; i < SEATS; i++) leave(&seats[i]);
    close(door);
    door = -1;
    memset(secret, 0, sizeof(secret));
}

static void answer(Seat *s, const char *status, const char *first, const char *second) {
    char head[300];
    size_t all = sizeof(STYLE) - 1 + strlen(first) + strlen(second);
    int n = snprintf(head, sizeof(head), "HTTP/1.1 %s\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: %zu\r\n"
                     "Cache-Control: no-store\r\nReferrer-Policy: no-referrer\r\nConnection: close\r\n\r\n", status, all);
    // small enough to fit in the socket's own buffer
    const char *parts[] = { head, STYLE, first, second };
    const size_t len[] = { (size_t)n, sizeof(STYLE) - 1, strlen(first), strlen(second) };
    for (int i = 0; i < 4; i++)
        for (size_t at = 0, tries = 0; at < len[i] && tries < 50;) {
            ssize_t k = send(s->fd, parts[i] + at, len[i] - at, MSG_NOSIGNAL);
            if (k > 0) at += k;
            else if (k < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) { usleep(2000); tries++; }
            else break;
        }
    shutdown(s->fd, SHUT_WR);
    leave(s);
}

static int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

// "link=https%3A%2F%2F..." -> the text
static void form_text(const char *in, char *out, size_t size) {
    size_t n = 0;
    for (; *in && *in != '&' && n + 1 < size; in++) {
        if (*in == '+') out[n++] = ' ';
        else if (*in == '%' && hex(in[1]) >= 0 && hex(in[2]) >= 0) { out[n++] = (char)(hex(in[1]) * 16 + hex(in[2])); in += 2; }
        else out[n++] = *in;
    }
    out[n] = 0;
}

static bool keep(const char *link) {
    Hook h;
    while (*link == ' ' || *link == '\r' || *link == '\n' || *link == '\t') link++;
    if (!hook_parse(link, &h)) return false;
    // written next to the old one first, so a full card can't lose both
    const char *tmp = HOOK_PATH ".new";
    FILE *f = fopen(tmp, "w");
    if (!f) return false;
    bool ok = fprintf(f, "https://discord.com/api/webhooks/%s/%s\n", h.id, h.token) > 0;
    ok = fclose(f) == 0 && ok;
    if (ok) { remove(HOOK_PATH); ok = rename(tmp, HOOK_PATH) == 0; }
    if (!ok) remove(tmp);
    return ok;
}

// True when the whole request is here.
static bool complete(const Seat *s, const char **body) {
    const char *end = strstr(s->buf, "\r\n\r\n");
    if (!end) return false;
    *body = end + 4;
    for (const char *l = strstr(s->buf, "\r\n"); l && l < end; l = strstr(l + 2, "\r\n"))
        if (!strncasecmp(l + 2, "Content-Length:", 15)) {
            long n = strtol(l + 17, NULL, 10);
            return n <= 0 || (size_t)n <= s->len - (size_t)(*body - s->buf);
        }
    return true;
}

static PhoneState serve(Seat *s, const char *body) {
    char want[32];
    size_t n = (size_t)snprintf(want, sizeof(want), "/%s ", secret);
    bool post = !strncmp(s->buf, "POST ", 5);
    const char *path = post ? s->buf + 5 : !strncmp(s->buf, "GET ", 4) ? s->buf + 4 : "";
    if (strncmp(path, want, n)) {
        wrong++;
        answer(s, "404 Not Found", "<h1>Not here</h1><p>Scan the code on your Switch again.</p>", "");
        return wrong > 60 ? Phone_Failed : Phone_Wait;                // someone is guessing
    }
    if (!post) { answer(s, "200 OK", FORM_PAGE, ""); return Phone_Wait; }
    char link[512] = "";
    if (!strncmp(body, "link=", 5)) form_text(body + 5, link, sizeof(link));
    bool ok = keep(link);
    memset(link, 0, sizeof(link));
    if (!ok) { answer(s, "200 OK", "<p class=bad>That is not a webhook link. It starts with https://discord.com/api/webhooks/</p>", FORM_PAGE); return Phone_Wait; }
    answer(s, "200 OK", "<h1>Done</h1><p>Your Switch has the link. You can close this page.</p>", "");
    return Phone_Done;
}

PhoneState phone_poll(void) {
    if (door < 0) return Phone_Failed;
    time_t now = time(NULL);
    int fd = accept(door, NULL, NULL);
    if (fd >= 0) {
        Seat *free_seat = NULL, *old = &seats[0];
        for (int i = 0; i < SEATS; i++) {
            if (seats[i].fd < 0 && !free_seat) free_seat = &seats[i];
            if (seats[i].since < old->since) old = &seats[i];
        }
        if (!free_seat) { leave(old); free_seat = old; }              // phones open spare connections and leave them
        no_wait(fd);
        free_seat->fd = fd;
        free_seat->since = now;
    }
    for (int i = 0; i < SEATS; i++) {
        Seat *s = &seats[i];
        if (s->fd < 0) continue;
        ssize_t n = recv(s->fd, s->buf + s->len, sizeof(s->buf) - 1 - s->len, 0);
        if (n > 0) {
            s->len += (size_t)n;
            s->buf[s->len] = 0;
            const char *body;
            if (complete(s, &body)) {
                PhoneState st = serve(s, body);
                if (st != Phone_Wait) return st;
            } else if (s->len >= sizeof(s->buf) - 1) answer(s, "413 Content Too Large", "<h1>Too much</h1>", "");
        } else if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK) || now - s->since > 20) leave(s);
    }
    return Phone_Wait;
}
