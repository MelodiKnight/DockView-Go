// The name of a game, from the control data that belongs to every title.
//
// The data starts with one entry per language, 0x300 bytes each, beginning with the name (at most 0x200 bytes).
// Newer titles pack that table: byte 0x3215 is 1, and the data starts with the packed size (16 bit) and raw DEFLATE.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

enum { NAME_ENTRY = 0x300, NAME_LONGEST = 0x200, NAMES_PLAIN = 16, NAMES_PACKED = 32, NAME_TABLE = 0x3000, NAME_PACKED_AT = 0x3215 };

// Place of a language in the table, by the console's own code ("en-US"). -1 = not there.
static inline int name_place(const char *code) {
    static const char *const order[] = { "en-US", "en-GB", "ja", "fr", "de", "es-419", "es", "it", "nl", "fr-CA",
                                         "pt", "ru", "ko", "zh-Hant", "zh-Hans", "pt-BR", "pl", "th" };
    if (!strcmp(code, "zh-TW")) code = "zh-Hant";
    if (!strcmp(code, "zh-CN")) code = "zh-Hans";
    for (int i = 0; i < (int)(sizeof(order) / sizeof(*order)); i++) if (!strcmp(code, order[i])) return i;
    return -1;
}

// 0: empty or not text. 1: only signs, like "???". 2: a name.
static inline int name_quality(const uint8_t *s) {
    int best = 0;
    for (size_t i = 0; i < NAME_LONGEST && s[i];) {
        const uint8_t c = s[i];
        const size_t more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : 9;
        if (more == 9 || i + more >= NAME_LONGEST || (c < 0x20 && c != '\n' && c != '\t')) return 0;
        for (size_t k = 1; k <= more; k++) if ((s[i + k] & 0xC0) != 0x80) return 0;
        const bool letter = more ? !(c == 0xC2 || c == 0xE2 || c == 0xEF) : (c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'z');
        if (best < 1) best = 1;
        if (letter) best = 2;
        i += more + 1;
    }
    return best;
}

static inline uint8_t *name_unpack(const uint8_t *data, int *entries) {
    const size_t room = NAMES_PACKED * NAME_ENTRY;
    size_t packed = data[0] | (size_t)data[1] << 8;
    if (packed > NAME_TABLE - 2) return NULL;
    uint8_t *out = (uint8_t *)calloc(1, room);
    z_stream z;
    memset(&z, 0, sizeof(z));
    if (!out || inflateInit2(&z, -MAX_WBITS) != Z_OK) { free(out); return NULL; }
    z.next_in = (Bytef *)(uintptr_t)(data + 2);
    z.avail_in = (uInt)packed;
    z.next_out = out;
    z.avail_out = (uInt)room;
    const int rc = inflate(&z, Z_FINISH);
    *entries = (int)(z.total_out / NAME_ENTRY);
    inflateEnd(&z);
    if ((rc != Z_STREAM_END && rc != Z_BUF_ERROR && rc != Z_OK) || !*entries) { free(out); return NULL; }
    return out;
}

// The name in the language at `place`, or else the first one that reads like a name.
static inline bool title_name(const void *control, int place, char *out, size_t size) {
    const uint8_t *data = (const uint8_t *)control;
    int entries = NAMES_PLAIN, best = -1, score = 0;
    uint8_t *own = NULL;
    if (data[NAME_PACKED_AT] == 1) {
        own = name_unpack(data, &entries);
        if (!own) return false;
        data = own;
    }
    for (int i = 0; i < entries; i++) {
        const int q = name_quality(data + i * NAME_ENTRY);
        const int points = q ? q * 4 + (i == place ? 2 : 0) + (i < 2 ? 1 : 0) : 0;     // the first two are English
        if (points > score) { score = points; best = i; }
    }
    if (best >= 0 && size) {
        const char *name = (const char *)data + best * NAME_ENTRY;
        size_t n = strnlen(name, NAME_LONGEST);
        if (n >= size) for (n = size - 1; n && ((uint8_t)name[n] & 0xC0) == 0x80; n--) {}
        memcpy(out, name, n);
        out[n] = 0;
    }
    free(own);
    return best >= 0;
}
