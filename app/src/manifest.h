/* manifest: memory-mapped Ludusavi index built by tools/make-manifest.mjs */
#pragma once
#ifndef SS_MANIFEST_H
#define SS_MANIFEST_H

#ifdef _WIN32
#include <windows.h>
#endif

#define SS_PATH_MAX 1024

typedef struct {
    char     name[128];
    char     exe[96];   /* process name from the manifest "launch" section */
    unsigned steam_id;  /* 0 when the manifest has no Steam app id */
    wchar_t  path[SS_PATH_MAX];
    char     source[64];
    char     kind[24];
    int needs_path;
    wchar_t install_path[SS_PATH_MAX];
} Suggestion;

/* Returns how many suggestions were produced (0..max).
 * is_taken(id, name) is called to skip games the caller already knows. */
int manifest_detect(const wchar_t* manifest_path,
                    Suggestion* out,
                    int max,
                    int (*is_taken)(const char* name));

/* Looks a game up by name and returns its Steam app id (0 when unknown). */
unsigned manifest_steam_id_by_name(const wchar_t* manifest_path, const char* name);

/* Expands Ludusavi placeholders into a concrete Windows path.
 * Returns 1 when the whole string was resolvable. */
int manifest_resolve(const char* raw, wchar_t* out, int cch);

/* Search catalog titles, including games not detected on this device. */
int manifest_search(const wchar_t* manifest_path, const char* query, Suggestion* out, int max);

#endif
