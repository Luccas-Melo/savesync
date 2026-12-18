#include "json.h"

#include <stdlib.h>
#include <string.h>

int json_parse(Json* j, const char* text, int len) {
    jsmn_parser p;
    jsmntok_t* toks;
    int need, got;

    j->toks = NULL;
    j->ntoks = 0;
    j->js = NULL;
    j->len = 0;
    if (!text || len <= 0) return 0;

    jsmn_init(&p);
    need = jsmn_parse(&p, text, (size_t)len, NULL, 0); /* counting pass */
    if (need <= 0) return 0;

    toks = (jsmntok_t*)calloc((size_t)need + 1, sizeof(jsmntok_t));
    if (!toks) return 0;

    jsmn_init(&p);
    got = jsmn_parse(&p, text, (size_t)len, toks, (unsigned)need);
    if (got < 0) { free(toks); return 0; }

    j->js = (const char*)malloc((size_t)len + 1);
    if (!j->js) { free(toks); return 0; }
    memcpy((char*)j->js, text, (size_t)len);
    ((char*)j->js)[len] = 0;

    j->toks = toks;
    j->ntoks = got;
    j->len = len;
    return got;
}

void json_free(Json* j) {
    free(j->toks);
    free((void*)j->js);
    j->toks = NULL;
    j->js = NULL;
    j->ntoks = 0;
}

/* index just past the subtree rooted at i */
static int subtree_end(const Json* j, int i) {
    int end = i + 1;
    int c, n;
    if (i < 0 || i >= j->ntoks) return i + 1;
    n = j->toks[i].size;
    for (c = 0; c < n; c++) end = subtree_end(j, end);
    return end;
}

int json_root(const Json* j) {
    return (j->ntoks > 0 && j->toks[0].type != JSMN_UNDEFINED) ? 0 : -1;
}

int json_get(const Json* j, int obj, const char* key) {
    int i, n;
    if (obj < 0 || obj >= j->ntoks) return -1;
    if (j->toks[obj].type != JSMN_OBJECT) return -1;

    n = j->toks[obj].size; /* number of key/value pairs */
    i = obj + 1;
    while (n-- > 0 && i < j->ntoks) {
        if (j->toks[i].type == JSMN_STRING) {
            int klen = j->toks[i].end - j->toks[i].start;
            if ((int)strlen(key) == klen &&
                memcmp(j->js + j->toks[i].start, key, (size_t)klen) == 0) {
                return i + 1;
            }
        }
        i = subtree_end(j, i); /* skip the value */
    }
    return -1;
}

int json_at(const Json* j, int arr, int index) {
    int i, n;
    if (arr < 0 || arr >= j->ntoks) return -1;
    if (j->toks[arr].type != JSMN_ARRAY) return -1;
    if (index < 0 || index >= j->toks[arr].size) return -1;

    n = index;
    i = arr + 1;
    while (n-- > 0) i = subtree_end(j, i);
    return i;
}

int json_len(const Json* j, int tok) {
    if (tok < 0 || tok >= j->ntoks) return 0;
    if (j->toks[tok].type != JSMN_ARRAY && j->toks[tok].type != JSMN_OBJECT) return 0;
    return j->toks[tok].size;
}

static int hex4(const char* s) {
    int v = 0, i;
    for (i = 0; i < 4; i++) {
        char c = s[i];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= c - '0';
        else if (c >= 'a' && c <= 'f') v |= c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') v |= c - 'A' + 10;
        else return -1;
    }
    return v;
}

static int put_utf8(char* out, int cb, int pos, unsigned cp) {
    if (cp < 0x80) {
        if (pos + 1 >= cb) return -1;
        out[pos++] = (char)cp;
    } else if (cp < 0x800) {
        if (pos + 2 >= cb) return -1;
        out[pos++] = (char)(0xC0 | (cp >> 6));
        out[pos++] = (char)(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        if (pos + 3 >= cb) return -1;
        out[pos++] = (char)(0xE0 | (cp >> 12));
        out[pos++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[pos++] = (char)(0x80 | (cp & 0x3F));
    } else {
        if (pos + 4 >= cb) return -1;
        out[pos++] = (char)(0xF0 | (cp >> 18));
        out[pos++] = (char)(0x80 | ((cp >> 12) & 0x3F));
        out[pos++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[pos++] = (char)(0x80 | (cp & 0x3F));
    }
    out[pos] = 0;
    return pos;
}

int json_str(const Json* j, int tok, char* out, int cb) {
    int i, n, pos = 0;
    if (!out || cb <= 0) return 0;
    out[0] = 0;
    if (tok < 0 || tok >= j->ntoks) return 0;
    if (j->toks[tok].type != JSMN_STRING) return 0;

    i = j->toks[tok].start;
    n = j->toks[tok].end;
    while (i < n) {
        char c = j->js[i];
        if (c == '\\' && i + 1 < n) {
            char e = j->js[i + 1];
            i += 2;
            switch (e) {
                case 'n': if (pos + 1 < cb) out[pos++] = '\n'; break;
                case 'r': if (pos + 1 < cb) out[pos++] = '\r'; break;
                case 't': if (pos + 1 < cb) out[pos++] = '\t'; break;
                case 'b': if (pos + 1 < cb) out[pos++] = '\b'; break;
                case 'f': if (pos + 1 < cb) out[pos++] = '\f'; break;
                case 'u': {
                    int cp;
                    if (i + 4 > n) { i = n; break; }
                    cp = hex4(j->js + i);
                    i += 4;
                    if (cp < 0) break;
                    if (cp >= 0xD800 && cp <= 0xDBFF && i + 6 <= n &&
                        j->js[i] == '\\' && j->js[i + 1] == 'u') {
                        int lo = hex4(j->js + i + 2);
                        if (lo >= 0xDC00 && lo <= 0xDFFF) {
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                            i += 6;
                        }
                    }
                    { int np = put_utf8(out, cb, pos, (unsigned)cp); if (np < 0) { out[pos] = 0; return 0; } pos = np; }
                    break;
                }
                default: /* \\ \" \/ */
                    if (pos + 1 < cb) out[pos++] = e;
                    break;
            }
        } else {
            if (pos + 1 < cb) out[pos++] = c;
            i++;
        }
    }
    out[pos] = 0;
    return pos;
}

long long json_int(const Json* j, int tok, long long def) {
    char tmp[64];
    int n;
    if (tok < 0 || tok >= j->ntoks) return def;
    if (j->toks[tok].type != JSMN_PRIMITIVE) return def;
    n = j->toks[tok].end - j->toks[tok].start;
    if (n <= 0 || n >= (int)sizeof(tmp)) return def;
    memcpy(tmp, j->js + j->toks[tok].start, (size_t)n);
    tmp[n] = 0;
    if (tmp[0] == 't' || tmp[0] == 'f' || tmp[0] == 'n') return def;
    return _strtoi64(tmp, NULL, 10);
}

int json_bool(const Json* j, int tok, int def) {
    int n;
    if (tok < 0 || tok >= j->ntoks) return def;
    if (j->toks[tok].type != JSMN_PRIMITIVE) return def;
    n = j->toks[tok].end - j->toks[tok].start;
    if (n == 4 && memcmp(j->js + j->toks[tok].start, "true", 4) == 0) return 1;
    if (n == 5 && memcmp(j->js + j->toks[tok].start, "false", 5) == 0) return 0;
    return def;
}
