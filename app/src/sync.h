/* sync: config, EmuSync-compatible cloud state, and the sync decision engine. */
#pragma once
#ifndef SS_SYNC_H
#define SS_SYNC_H

#ifdef _WIN32
#include <windows.h>
#endif

#define SS_MAX_GAMES 128
#define SS_PATH_MAX  1024

typedef struct {
    char     id[64];
    char     name[128];
    char     exe[96];   /* process name that triggers the lifecycle hooks */
    unsigned steam_id;  /* 0 = desconhecido; usado para artwork */
    wchar_t  path[SS_PATH_MAX];
    int      auto_sync;
} Game;

typedef struct {
    char    device_id[64];
    wchar_t remote[SS_PATH_MAX];        /* used when transport == folder */
    int     transport;                  /* 0 = folder, 1 = rclone, 2 = Google Drive */
    wchar_t rclone_remote[SS_PATH_MAX]; /* e.g. "gdrive:EmuSync_Data" */
    wchar_t rclone_path[SS_PATH_MAX];   /* optional explicit rclone.exe */
    int     interval_sec;
    int     game_count;
    Game    games[SS_MAX_GAMES];
} Config;

typedef enum {
    SYNC_UNKNOWN = 0,
    SYNC_NEEDS_DOWNLOAD = 1,
    SYNC_NEEDS_UPLOAD = 2,
    SYNC_IN_SYNC = 3,
    SYNC_UNSET_DIR = 4,
    SYNC_CONFLICT = 5
} SyncStatus;

typedef struct {
    int total;
    int uploaded;
    int downloaded;
    int in_sync;
    int failed;
    int no_dir;
} SyncReport;

/* mirror of EmuSync's GameMetaData (the short JSON keys are theirs) */
typedef struct GameMeta {
    char     id[64];
    char     name[128];
    int      auto_sync;
    char     last_synced_from[64];
    FILETIME last_sync;
    int      has_last_sync;
    FILETIME last_write;
    int      has_last_write;
    long long storage_bytes;
    int      max_local_backups;
    char     raw[4096]; /* verbatim JSON for entries we do not manage */
    int      have_raw;
} GameMeta;

typedef struct {
    FILETIME latest_write;
    int      has_latest_write;
    long long bytes;
    int      file_count;
    int      dir_exists;
} ScanResult;

/* config.json lives in %LOCALAPPDATA%\SaveSync */
int  cfg_load(Config* c);
int  cfg_save(const Config* c);
int  cfg_find_game(Config* c, const char* id);

void scan_dir(const wchar_t* path, ScanResult* out);
SyncStatus sync_decide(const ScanResult* scan, const Game* g, const GameMeta* meta);

/* cloud state (game-list.json / game-<id>-metadata.json) */
int  state_read_meta(const Config* c, const char* game_id, struct GameMeta* out);
int  state_write_meta(const Config* c, const struct GameMeta* meta);
int  state_upsert_game_list(const Config* c, const struct GameMeta* meta);

SyncReport sync_run(Config* c, int force_mode /* 0=auto 1=upload 2=download */);

/* single game, used by the lifecycle watchdog */
#define SYNC_ONE_FAILED   0
#define SYNC_ONE_UPLOADED 1
#define SYNC_ONE_DOWNLOADED 2
#define SYNC_ONE_IN_SYNC  3
#define SYNC_ONE_SKIPPED  4
#define SYNC_ONE_CONFLICT 5
int sync_one(Config* c, int index, int force_mode);
int sync_resolve(Config* c,int index,int use_local,int expected_revision);
SyncReport sync_run_auto(Config* c);

const char* sync_status_name(SyncStatus s);

#endif


int sync_restore(Config* c, int index, int revision);

SyncStatus sync_game_status(const Config* c, const Game* g, const ScanResult* scan, const GameMeta* meta);

int sync_restore_local(Config* c,int index,const wchar_t* archive,const char* local_digest,int local_exists);
int sync_publish_recovery(Config* c,int index,int expected_revision);
int sync_restore_archive(Config* c,int index,const wchar_t* archive,int expected_revision,const char* local_digest,int local_exists);
