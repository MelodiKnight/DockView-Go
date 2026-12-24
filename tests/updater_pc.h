// What the updater needs from the console, for the tests on a PC.
#pragma once
#include <openssl/evp.h>
typedef EVP_MD_CTX *Sum;
static void sum_start(Sum *s) { *s = EVP_MD_CTX_new(); EVP_DigestInit_ex(*s, EVP_sha256(), NULL); }
static void sum_add(Sum *s, const void *p, size_t n) { EVP_DigestUpdate(*s, p, n); }
static void sum_end(Sum *s, uint8_t out[32]) { EVP_DigestFinal_ex(*s, out, NULL); EVP_MD_CTX_free(*s); }
static bool health_restart(void) { return true; }
