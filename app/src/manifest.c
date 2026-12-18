#include "manifest.h"
#include "util.h"

#include <stdlib.h>
#include <string.h>

#define HDR_SIZE 48

typedef struct {
    HANDLE file;
    HANDLE map;
    const unsigned char* base;
    unsigned size;
    unsigned gameCount, stringCount, blobSize;
    unsigned strOffOff, blobOff, gameOff, entryOff, entryCount;
    unsigned exeOff, exeCount;
} Manifest;

static unsigned rd32(const unsigned char* p) {
    return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

static const char* mstr(const Manifest* m, unsigned idx) {
    if (idx >= m->stringCount) return "";
    {
        unsigned off = rd32(m->base + m->strOffOff + idx * 4u);
        if (off >= m->blobSize) return "";
        return (const char*)(m->base + m->blobOff + off);
    }
}

static void mclose(Manifest* m) {
    if (!m) return;
    if (m->base) UnmapViewOfFile(m->base);
    if (m->map) CloseHandle(m->map);
    if (m->file && m->file != INVALID_HANDLE_VALUE) CloseHandle(m->file);
    free(m);
}

static Manifest* mopen(const wchar_t* path) {
    Manifest* m;
    LARGE_INTEGER sz;

    m = (Manifest*)calloc(1, sizeof(Manifest));
    if (!m) return NULL;

    m->file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                          FILE_ATTRIBUTE_NORMAL, NULL);
    if (m->file == INVALID_HANDLE_VALUE) { mclose(m); return NULL; }

    if (!GetFileSizeEx(m->file, &sz) || sz.QuadPart < HDR_SIZE || sz.QuadPart > 0x7FFFFFFF) {
        mclose(m);
        return NULL;
    }
    m->size = (unsigned)sz.QuadPart;

    m->map = CreateFileMappingW(m->file, NULL, PAGE_READONLY, 0, 0, NULL);
    if (!m->map) { mclose(m); return NULL; }

    m->base = (const unsigned char*)MapViewOfFile(m->map, FILE_MAP_READ, 0, 0, 0);
    if (!m->base) { mclose(m); return NULL; }

    if (memcmp(m->base, "SSMF", 4) != 0 || rd32(m->base + 4) != 3) { mclose(m); return NULL; }

    m->gameCount   = rd32(m->base + 8);
    m->stringCount = rd32(m->base + 12);
    m->blobSize    = rd32(m->base + 16);
    m->strOffOff   = rd32(m->base + 20);
    m->blobOff     = rd32(m->base + 24);
    m->gameOff     = rd32(m->base + 28);
    m->entryOff    = rd32(m->base + 32);
    m->entryCount  = rd32(m->base + 36);
    m->exeOff      = rd32(m->base + 40);
    m->exeCount    = rd32(m->base + 44);

    if (m->gameOff + m->gameCount * 24u > m->size ||
        m->entryOff + m->entryCount * 8u > m->size ||
        m->blobOff + m->blobSize > m->size ||
        m->strOffOff + m->stringCount * 4u > m->size ||
        m->exeOff + m->exeCount * 4u > m->size) {
        mclose(m);
        return NULL;
    }
    return m;
}

/* ------------------------------------------------------------ placeholders */

static const wchar_t* env_path(const wchar_t* var, wchar_t* buf, int cch) {
    DWORD n = GetEnvironmentVariableW(var, buf, (DWORD)cch);
    return (n > 0 && n < (DWORD)cch) ? buf : NULL;
}

static int placeholder_value(const char* name, wchar_t* out, int cch) {
    wchar_t tmp[MAX_PATH * 2];

    if (strcmp(name, "home") == 0) return env_path(L"USERPROFILE", out, cch) && 1;
    if (strcmp(name, "winAppData") == 0) return env_path(L"APPDATA", out, cch) && 1;
    if (strcmp(name, "winLocalAppData") == 0) return env_path(L"LOCALAPPDATA", out, cch) && 1;
    if (strcmp(name, "winProgramData") == 0) return env_path(L"ProgramData", out, cch) && 1;
    if (strcmp(name, "winPublic") == 0) return env_path(L"PUBLIC", out, cch) && 1;
    if (strcmp(name, "winDir") == 0) {
        if (env_path(L"SystemRoot", tmp, MAX_PATH * 2) || env_path(L"windir", tmp, MAX_PATH * 2)) {
            wcsncpy_s(out, (size_t)cch, tmp, _TRUNCATE);
            return 1;
        }
        return 0;
    }
    if (strcmp(name, "winDocuments") == 0) {
        if (!env_path(L"USERPROFILE", tmp, MAX_PATH * 2)) return 0;
        _snwprintf_s(out, (size_t)cch, _TRUNCATE, L"%ls\\Documents", tmp);
        return 1;
    }
    if (strcmp(name, "osUserName") == 0) {
        const wchar_t* leaf;
        if (!env_path(L"USERPROFILE", tmp, MAX_PATH * 2)) return 0;
        leaf = wcsrchr(tmp, L'\\');
        wcsncpy_s(out, (size_t)cch, leaf ? leaf + 1 : tmp, _TRUNCATE);
        return 1;
    }
    return 0;
}

int manifest_resolve(const char* raw, wchar_t* out, int cch) {
    char u8[SS_PATH_MAX * 2];
    int n = 0;
    const char* p = raw;

    if (!raw || !out || cch <= 0) return 0;
    out[0] = 0;
    if (!p) return 0;

    while (*p) {
        if (*p == '<') {
            const char* end = strchr(p, '>');
            char name[32];
            wchar_t val[MAX_PATH * 2];
            char val8[SS_PATH_MAX * 2];
            int len;

            if (!end) return 0;
            len = (int)(end - p - 1);
            if (len <= 0 || len >= (int)sizeof(name)) return 0;
            memcpy(name, p + 1, (size_t)len);
            name[len] = 0;

            if (!placeholder_value(name, val, MAX_PATH * 2)) return 0;
            w_to_u8(val, val8, sizeof(val8));
            {
                int k;
                for (k = 0; val8[k] && n < (int)sizeof(u8) - 1; k++) u8[n++] = val8[k];
            }
            p = end + 1;
        } else {
            if (n >= (int)sizeof(u8) - 1) return 0;
            u8[n++] = *p++;
        }
    }
    u8[n] = 0;

    /* a save path can end in a glob: the folder before the first '*' is what we test */
    { char* star = strchr(u8, '*'); if (star) { *star = 0; n = (int)(star - u8); } }

    /* strip trailing separators */
    while (n > 0 && (u8[n - 1] == '/' || u8[n - 1] == '\\')) u8[--n] = 0;
    if (n == 0) return 0;

    /* manifest uses forward slashes; the rest of the app speaks Windows */
    { int k; for (k = 0; k < n; k++) if (u8[k] == '/') u8[k] = '\\'; }

    u8_to_w(u8, out, cch);
    return out[0] != 0;
}

/* --------------------------------------------------------------- detection */

int manifest_detect(const wchar_t* manifest_path,
                    Suggestion* out,
                    int max,
                    int (*is_taken)(const char* name)) {
    Manifest* m = mopen(manifest_path);
    unsigned i;
    int found = 0;
    int pass;

    if (!m) { LOGE("manifest: cannot open %ls", manifest_path); return -1; }

    /* Two passes: paths tagged "save" first, then everything else. Without this
     * a config/mod folder that happens to exist wins over the real save dir. */
    for (pass = 0; pass < 2 && found < max; pass++) {
        for (i = 0; i < m->gameCount && found < max; i++) {
            unsigned gbase = m->gameOff + i * 24u;
            const char* name = mstr(m, rd32(m->base + gbase));
            unsigned first = rd32(m->base + gbase + 4);
            unsigned count = rd32(m->base + gbase + 8);
            unsigned efirst = rd32(m->base + gbase + 12);
            unsigned ecount = rd32(m->base + gbase + 16);
            unsigned steam_id = rd32(m->base + gbase + 20);
            unsigned e;
            int dup = 0, k;

            if (!name || !name[0]) continue;
            if (is_taken && is_taken(name)) continue;
            for (k = 0; k < found; k++)
                if (strcmp(out[k].name, name) == 0) { dup = 1; break; }
            if (dup) continue;

            for (e = 0; e < count; e++) {
                unsigned idx = first + e;
                unsigned flags;
                const char* raw;
                wchar_t path[SS_PATH_MAX];

                if (idx >= m->entryCount) break;
                flags = rd32(m->base + m->entryOff + idx * 8u + 4);
                if (pass == 0 && !(flags & 1)) continue; /* only "save" tags */
                if (pass == 1 && (flags & 1)) continue;  /* already tried */

                raw = mstr(m, rd32(m->base + m->entryOff + idx * 8u));
                if (!manifest_resolve(raw, path, SS_PATH_MAX)) continue;

                /* only directories: the agent zips a folder, like EmuSync does */
                if (ss_dir_exists(path)) {
                    memset(&out[found],0,sizeof(Suggestion));
                    _snprintf_s(out[found].name, sizeof(out[found].name), _TRUNCATE, "%s", name);
                    wcsncpy_s(out[found].path, SS_PATH_MAX, path, _TRUNCATE);
                    out[found].exe[0] = 0;
                    out[found].steam_id = steam_id;
                    if (ecount > 0 && efirst < m->exeCount) {
                        const char* xn = mstr(m, rd32(m->base + m->exeOff + efirst * 4u));
                        _snprintf_s(out[found].exe, sizeof(out[found].exe), _TRUNCATE, "%s", xn);
                    }
                    found++;
                    break;
                }
            }
        }
    }

    mclose(m);
    return found;
}

unsigned manifest_steam_id_by_name(const wchar_t* manifest_path, const char* name) {
    Manifest* m = mopen(manifest_path);
    unsigned i;
    unsigned id = 0;

    if (!m) return 0;
    for (i = 0; i < m->gameCount; i++) {
        unsigned gbase = m->gameOff + i * 24u;
        const char* candidate = mstr(m, rd32(m->base + gbase));
        if (candidate && _stricmp(candidate, name) == 0) {
            id = rd32(m->base + gbase + 20);
            break;
        }
    }
    mclose(m);
    return id;
}



/* Catalog lookup is independent of detection: manually configured games may
 * have no installed save folder yet. Resolve existing save locations only. */
int manifest_search(const wchar_t* manifest_path, const char* query, Suggestion* out, int max) {
    Manifest* m;
    unsigned i;
    int found = 0;
    size_t qlen = strlen(query);
    if (qlen < 2) return 0;
    m = mopen(manifest_path);
    if (!m) return -1;
    for (i = 0; i < m->gameCount && found < max; i++) {
        unsigned gb = m->gameOff + i * 24u;
        const char* name = mstr(m, rd32(m->base + gb));
        const char* p;
        unsigned first, count, ef, ec, e;
        int pass, match = 0;
        for (p = name; *p; p++) if (_strnicmp(p, query, qlen) == 0) { match = 1; break; }
        if (!match) continue;
        memset(&out[found], 0, sizeof(Suggestion));
        _snprintf_s(out[found].name, sizeof(out[found].name), _TRUNCATE, "%s", name);
        out[found].steam_id = rd32(m->base + gb + 20);
        ef = rd32(m->base + gb + 12); ec = rd32(m->base + gb + 16);
        if (ec && ef < m->exeCount) _snprintf_s(out[found].exe, sizeof(out[found].exe), _TRUNCATE, "%s", mstr(m, rd32(m->base + m->exeOff + ef * 4u)));
        first = rd32(m->base + gb + 4); count = rd32(m->base + gb + 8);
        for (pass = 0; pass < 2 && !out[found].path[0]; pass++) {
            for (e = 0; e < count && first + e < m->entryCount; e++) {
                unsigned eb = m->entryOff + (first + e) * 8u;
                unsigned flags = rd32(m->base + eb + 4);
                wchar_t local[SS_PATH_MAX];
                if ((pass == 0) != ((flags & 1) != 0)) continue;
                if (manifest_resolve(mstr(m, rd32(m->base + eb)), local, SS_PATH_MAX) && ss_dir_exists(local)) {
                    wcscpy_s(out[found].path, SS_PATH_MAX, local); break;
                }
            }
        }
        found++;
    }
    mclose(m);
    return found;
}
