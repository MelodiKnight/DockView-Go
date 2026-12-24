// A small page for the phone: the user pastes the webhook link there instead of typing it with a controller.
//
// Only while its screen is open, only in the home network, and only for who knows the address: it ends in a random
// word that is new every time. Nothing is ever sent back but the page itself.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PHONE_PORT 6980

typedef enum { Phone_Wait, Phone_Done, Phone_Failed } PhoneState;

bool phone_open(const uint8_t random[8], char *word, size_t size);     // word: the end of the address
PhoneState phone_poll(void);                                           // once per frame, never waits
void phone_close(void);
