/* v2: revisioned snapshots with per-file hashes, conflict detection and
 * history. Lives beside the v1 (EmuSync-compatible) files, never replaces them. */
#pragma once
#ifndef SS_V2_H
#define SS_V2_H

#include "sync.h"
#include "util.h"

#define V2_MAX_FILES 4096
#define V2_MAX_HISTORY 64

typedef struct {
    char      path[256];
    char      hash[65];
    long long size;
} V2File;

typedef struct {
    V2File*   files;
    int       count;
    int       cap;
    long long bytes;
    char      digest[65];   /* sha256 over the sorted file list */
    int       overflow;     /* more files than we were willing to track */
} V2Manifest;

typedef struct {
    int  exists;
    int  revision;
    int  parent;
    int  files;
    long long bytes;
    char device[64];
    char written_at[40];
} V2Head;

typedef struct {
    int  revision;
    int  parent;
    long long bytes;
    char device[64];
    char stamp[24];
} V2HistEntry;

/* local */
int  v2_scan(const wchar_t* dir, V2Manifest* m);
void v2_free(V2Manifest* m);
int  v2_state_read(const char* game_id, int* base_rev, char* hash, int cb);
int  v2_state_write(const char* game_id, int base_rev, const char* hash);

/* cloud */
int  v2_head_read(const Config* c, const char* game_id, V2Head* out);
int  v2_head_write(const Config* c, const char* game_id, const V2Head* h);
int  v2_manifest_write(const Config* c, const char* game_id, const V2Manifest* m, int revision);
int  v2_index_read(const Config* c, const char* game_id, V2HistEntry* out, int max);
void v2_history_name(const char* game_id, const V2HistEntry* e, char* out, int cb);
int  v2_index_add(const Config* c, const char* game_id, const V2HistEntry* e);
int  v2_manifest_digest(const Config* c, const char* game_id, char* digest, int cb);
int  v2_history_fetch(const Config* c, const char* game_id, int revision, const wchar_t* dst_zip);
int  v2_prune(const Config* c, const char* game_id, int keep);

#endif

void v2_cleanup_preview(const Config* c,int index,SB* out);
void v2_cleanup_apply(const Config* c,int index,const char* ticket,SB* out);
void v2_cleanup_discard(const char* ticket);
