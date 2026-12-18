/* sha256: compact public-domain style implementation (FIPS 180-4). */
#pragma once
#ifndef SS_SHA256_H
#define SS_SHA256_H

#ifdef _WIN32
#include <windows.h>
#endif

typedef struct {
    unsigned int state[8];
    unsigned long long bits;
    unsigned char buf[64];
    size_t buflen;
} Sha256;

void sha256_init(Sha256* c);
void sha256_update(Sha256* c, const void* data, size_t len);
void sha256_final(Sha256* c, unsigned char out[32]);

/* Lowercase hex of the digest. */
void sha256_hex(const unsigned char digest[32], char* out, int cb);
/* Hashes a file; returns 1 on success. */
int sha256_file(const wchar_t* path, char* hex_out, int cb);

#endif
