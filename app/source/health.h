// Is everything there and working? For the line at the top right, and the "Find a problem" page.
#pragma once
#include <stdbool.h>
#include "report.h"

typedef struct {
    bool installed, at_boot, running, login, internet, webhook, twice;    // twice: another Discord module runs as well
    char user[64];
    char state[16], doing[160];      // what the module wrote last: live / idle / error / login / off, and a text
    bool fresh;                      // written a moment ago
    int clock_off;                   // minutes the console's clock is wrong
} Health;

void health_open(void);
void health_close(void);
void health_look(Health *h);
bool health_start(char *why, size_t size);    // starts the module. why: what went wrong, or empty
bool health_restart(void);                    // after an update
void health_report(const Health *h, Report *r);
