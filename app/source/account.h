// The user's Discord account: logging in with a phone, and a test status.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "report.h"

typedef struct {
    char device[512];          // secret: whoever has it gets the login
    char code[24], link[160];  // for the user: to type, or as a QR code
    int every;                 // seconds between two questions
    long ask_at, ends_at;
} Login;

typedef enum { Login_Waiting, Login_Ok, Login_Refused } LoginResult;

bool login_begin(Login *l, char *why, size_t why_size);
LoginResult login_ask(Login *l, char *name, size_t name_size);   // once per frame; asks Discord only when it is time
bool account_there(void);
void account_name(char *name, size_t size);
void account_forget(void);

// Shows "DockView Go test" on Discord, step by step in the report. test_end takes it away again.
void test_begin(Report *r);
void test_end(void);
