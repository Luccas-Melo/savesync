/* json: read side is jsmn (MIT), write side is hand-rolled over SB. */
#pragma once
#ifndef SS_JSON_H
#define SS_JSON_H

#include "util.h"

/* one implementation TU: src/jsmn_impl.c */
#ifndef JSMN_HEADER
#define JSMN_HEADER
#endif
#include "vendor/jsmn.h"

typedef struct {
    jsmntok_t* toks;
    int ntoks;
    const char* js; /* owned copy, NUL terminated */
    int len;
} Json;

int  json_parse(Json* j, const char* text, int len);
void json_free(Json* j);

/* token navigation: -1 means "not found / not an object" */
int  json_root(const Json* j);
int  json_get(const Json* j, int obj, const char* key);
int  json_at(const Json* j, int arr, int index);
int  json_len(const Json* j, int tok);

/* typed accessors; return the default when the token is missing/mistyped */
int  json_str(const Json* j, int tok, char* out, int cb);
long long json_int(const Json* j, int tok, long long def);
int  json_bool(const Json* j, int tok, int def);

#endif
