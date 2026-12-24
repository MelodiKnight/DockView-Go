// Gets a newer version from this project's own releases on GitHub.
#pragma once
#include <stdbool.h>
#include "report.h"

void updater_open(const char *own_path);     // looks for a new version in the background. own_path: this .nro
void updater_close(void);
const char *updater_new(void);               // "v0.2.0", or NULL while there is none
void updater_run(Report *r);                 // looks again, and installs what is new
