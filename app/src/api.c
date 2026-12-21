#include "sha256.h"
#include "game_catalog.h"
#include "api.h"
#include "media.h"
#include "local_security.h"
#include "api_request.h"
#include "detection.h"
#include "restore.h"
#include "progress.h"
#include "app.h"
#include "sync.h"
#include "v2.h"
#include "json.h"
#include "guard.h"
#include "manifest.h"
#include "ports.h"
#include "port_profiles.h"
#include "transport.h"
#include "gdrive.h"
#include "zip.h"
#include "events.h"
#include "webui.h"
#include "gameinfo.h"
#include "tray_menu.h"
#include "preferences.h"
#include "update.h"

#define SS_VERSION_CURRENT L"0.1.5"

/* pending update info returned by "update-check" and used by "update-start" */
static UpdateInfo g_pending;
static int g_pending_valid;

#include <stdlib.h>
#include <string.h>


#define API_PIPE L"\\\\.\\pipe\\savesync"
#define API_MAX_REQ 8192
#define API_MAX_REPLY (256 * 1024)

/* Separate from the sync mutex: a slow transfer cannot block library reads. */
static SRWLOCK g_config_lock = SRWLOCK_INIT;
static Config g_present_config;
static int g_present_ready = 0;
void api_publish_config(const Config* config) {
    AcquireSRWLockExclusive(&g_config_lock);
    g_present_config = *config; g_present_ready = 1;
    ReleaseSRWLockExclusive(&g_config_lock);
}
static int presentation_config(Config* out) {
    int ready;
    AcquireSRWLockShared(&g_config_lock);
    ready = g_present_ready;
    if (ready) *out = g_present_config;
    ReleaseSRWLockShared(&g_config_lock);
    return ready || cfg_load(out) == 1;
}

/* ------------------------------------------------------------------- token */

static void api_token_impl(char* out, int cb) {
    wchar_t dir[SS_PATH_MAX];
    wchar_t path[SS_PATH_MAX];
    FILE* f;

    out[0] = 0;
    ss_data_dir(dir, SS_PATH_MAX);
    ss_ensure_dir(dir);
    ss_path_join(dir, L"api-token.txt", path, SS_PATH_MAX);

    f = _wfopen(path, L"rb");
    if (f) {
        char buf[128];
        size_t n = fread(buf, 1, sizeof(buf) - 1, f);
        fclose(f);
        buf[n] = 0;
        while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r' || buf[n - 1] == ' ')) buf[--n] = 0;
        if (ss_token_valid(buf)) { _snprintf_s(out, (size_t)cb, _TRUNCATE, "%s", buf); return; }
    }

    /* A failed OS RNG must never produce a usable credential. */
    if(!ss_random_token(out,cb)){LOGE("api: secure random generation failed");return;}
    {
        SECURITY_ATTRIBUTES sa;PSECURITY_DESCRIPTOR descriptor=NULL;HANDLE file;DWORD wrote=0;
        if(!ss_private_security(&sa,&descriptor)){out[0]=0;return;}
        /* CREATE_NEW avoids following an existing link or truncating another file. */
        file=CreateFileW(path,GENERIC_WRITE,0,&sa,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        LocalFree(descriptor);
        if(file==INVALID_HANDLE_VALUE){out[0]=0;return;}
        if(!WriteFile(file,out,32,&wrote,NULL)||wrote!=32||!FlushFileBuffers(file)){out[0]=0;CloseHandle(file);DeleteFileW(path);return;}
        CloseHandle(file);
    }
}

/* Serialize first-use creation: concurrent startup requests share one credential. */
void api_token(char* out,int cb){static SRWLOCK lock=SRWLOCK_INIT;if(!out||cb<=0)return;out[0]=0;if(cb<33)return;AcquireSRWLockExclusive(&lock);api_token_impl(out,cb);ReleaseSRWLockExclusive(&lock);}

/* ---------------------------------------------------------------- helpers */

static void sb_kv_str(SB* sb, const char* key, const char* value, int first) {
    if (!first) sb_putc(sb, ',');
    sb_putc(sb, '"'); sb_puts(sb, key); sb_puts(sb, "\":\"");
    sb_puts_json(sb, value ? value : "");
    sb_putc(sb, '"');
}

/* The manifest has no platform field, so derive it from the paths we already
 * store. This is display metadata: unknown paths stay "PC". */
static void platform_of(const Game* g, char* name, int ncb, char* system, int scb) {
    static const struct { const char* needle; const char* name; const char* system; } k[] = {
        { "citron", "Citron", "Switch" },
        { "eden", "Eden", "Switch" },
        { "sudachi", "Sudachi", "Switch" },
        { "dolphin",     "Dolphin",     "GameCube / Wii" },
        { "pcsx2",       "PCSX2",       "PlayStation 2" },
        { "rpcs3",       "RPCS3",       "PlayStation 3" },
        { "retroarch",   "RetroArch",   "Multi-sistema" },
        { "cemu",        "Cemu",        "Wii U" },
        { "yuzu",        "Yuzu",        "Switch" },
        { "suyu",        "Suyu",        "Switch" },
        { "ryujinx",     "Ryujinx",     "Switch" },
        { "ppsspp",      "PPSSPP",      "PSP" },
        { "duckstation", "DuckStation", "PlayStation 1" },
        { "citra",       "Citra",       "3DS" },
        { "melonds",     "melonDS",     "Nintendo DS" },
        { "xemu",        "xemu",        "Xbox" },
        { "cemu",        "Cemu",        "Wii U" },
        { "epsxe",       "ePSXe",       "PlayStation 1" },
        { "snes9x",      "Snes9x",      "SNES" },
        { "mgba",        "mGBA",        "Game Boy Advance" },
        { "project64",   "Project64",   "Nintendo 64" }
    };
    char hay[SS_PATH_MAX * 3];
    char lower[SS_PATH_MAX * 3];
    char path_u8[SS_PATH_MAX * 2];
    size_t i, k2;

    _snprintf_s(name, (size_t)ncb, _TRUNCATE, "PC");
    system[0] = 0;

    w_to_u8(g->path, path_u8, sizeof(path_u8));
    _snprintf_s(hay, sizeof(hay), _TRUNCATE, "%s %s", path_u8, g->exe);

    for (i = 0; hay[i] && i < sizeof(lower) - 1; i++) {
        char ch = hay[i];
        if (ch >= 'A' && ch <= 'Z') ch = (char)(ch - 'A' + 'a');
        lower[i] = ch;
    }
    lower[i] = 0;

    for (k2 = 0; k2 < sizeof(k) / sizeof(k[0]); k2++) {
        if (strstr(lower, k[k2].needle)) {
            _snprintf_s(name, (size_t)ncb, _TRUNCATE, "%s", k[k2].name);
            _snprintf_s(system, (size_t)scb, _TRUNCATE, "%s", k[k2].system);
            return;
        }
    }
}

/* ------------------------------------------------------------- autostart */

static int autostart_enabled(void) {
    HKEY k;
    LONG r;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                      0, KEY_READ, &k) != ERROR_SUCCESS) {
        return 0;
    }
    r = RegQueryValueExW(k, L"SaveSync", NULL, NULL, NULL, NULL);
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}

static int autostart_set(int on) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                      0, KEY_SET_VALUE, &k) != ERROR_SUCCESS) {
        return 0;
    }
    if (on) {
        wchar_t exe[MAX_PATH];
        wchar_t command[MAX_PATH + 3];
        DWORD n = GetModuleFileNameW(NULL, exe, MAX_PATH);
        if (!n || n >= MAX_PATH) { RegCloseKey(k); return 0; }
        _snwprintf_s(command, MAX_PATH + 3, _TRUNCATE, L"\"%ls\"", exe);
        n = (DWORD)wcslen(command);
        LONG r = RegSetValueExW(k, L"SaveSync", 0, REG_SZ, (const BYTE*)command,
                                (DWORD)((n + 1) * sizeof(wchar_t)));
        RegCloseKey(k);
        return r == ERROR_SUCCESS;
    }
    RegDeleteValueW(k, L"SaveSync");
    RegCloseKey(k);
    return 1;
}

static void sb_game_data(SB* sb, const Game* g, int index, const ScanResult* scan, const GameMeta* meta, SyncStatus st,int remote_revision,const V2Head* remote_head,int remote_checked) {
    char path_u8[SS_PATH_MAX * 2];
    w_to_u8(g->path, path_u8, sizeof(path_u8));
    sb_puts(sb, "{\"index\":");
    sb_printf(sb, "%d", index);
    sb_kv_str(sb, "id", g->id, 0);
    {char display[128];catalog_display_name(g->name,display,sizeof(display));sb_kv_str(sb,"name",display,0);}
    sb_kv_str(sb, "path", path_u8, 0);
    sb_kv_str(sb, "exe", g->exe, 0);
    if(recovery_pending(g->id))st=SYNC_CONFLICT;
    sb_kv_str(sb, "status", sync_status_name(st), 0);
    sb_printf(sb,",\"recoveryPending\":%s,\"remoteChecked\":%s",recovery_pending(g->id)?"true":"false",remote_checked?"true":"false");
    sb_printf(sb,",\"remoteRevision\":%d",remote_revision);
    if (scan && scan->has_latest_write) { char iso[64]; ft_to_iso8601(&scan->latest_write,iso,sizeof(iso)); sb_kv_str(sb,"localUpdatedAt",iso,0); }
    if (remote_head && remote_head->exists) {
        sb_printf(sb,",\"cloudBytes\":%lld,\"cloudFiles\":%d",remote_head->bytes,remote_head->files);
        sb_kv_str(sb,"cloudUpdatedAt",remote_head->written_at,0);
        sb_kv_str(sb,"cloudDevice",remote_head->device,0);
    }
    {
        char platform[48] = { 0 }, system[48] = { 0 };
        platform_of(g, platform, sizeof(platform), system, sizeof(system));
        sb_kv_str(sb, "platform", platform, 0);
        sb_kv_str(sb, "system", system, 0);
    }
    if (meta->has_last_sync) {
        char iso[64];
        ft_to_iso8601(&meta->last_sync, iso, sizeof(iso));
        sb_kv_str(sb, "syncedAt", iso, 0);
    } else {
        sb_kv_str(sb, "syncedAt", "", 0);
    }
    sb_kv_str(sb, "syncedFrom", meta->last_synced_from, 0);
    sb_printf(sb, ",\"steamId\":%u", g->steam_id);
    if (g->steam_id) {
        char cover[192];
        _snprintf_s(cover, sizeof(cover), _TRUNCATE,
                    "https://cdn.cloudflare.steamstatic.com/steam/apps/%u/capsule_616x353.jpg",
                    g->steam_id);
        sb_kv_str(sb, "coverUrl", cover, 0);
    } else {
        sb_kv_str(sb, "coverUrl", "", 0);
    }
    sb_puts(sb, ",\"auto\":");
    sb_puts(sb, g->auto_sync ? "true" : "false");
    sb_puts(sb, ",\"running\":");
    sb_puts(sb, guard_is_running(index) ? "true" : "false");
    if (scan) sb_printf(sb, ",\"files\":%d,\"bytes\":%lld,\"statsPending\":false}", scan->file_count, scan->bytes);
    else sb_puts(sb, ",\"files\":null,\"bytes\":null,\"statsPending\":true}");
}

static void sb_game_json(SB* sb, const Game* g, int index) {
    ScanResult scan; GameMeta meta; SyncStatus status;
    scan_dir(g->path, &scan);
    if (!state_read_meta(app_config(), g->id, &meta)) memset(&meta, 0, sizeof(meta));
    status = sync_game_status(app_config(), g, &scan, &meta);
    {V2Head head;int revision=status==SYNC_CONFLICT&&v2_head_read(app_config(),g->id,&head)==1?head.revision:0;sb_game_data(sb,g,index,&scan,&meta,status,revision,revision>0?&head:NULL,revision>0);}
}

static int request_token_ok(const char* given) {
    char expected[128];
    api_token(expected, sizeof(expected));
    return ss_token_equal(given, expected);
}

static int api_taken(const char* name) {
    Config* c = app_config();
    char slug[64];
    int i;
    if (!name || !name[0]) return 0;
    app_slug(name, slug, sizeof(slug));
    for (i = 0; i < c->game_count; i++) {
        if (_stricmp(c->games[i].name, name) == 0) return 1;
        if (strcmp(c->games[i].id, slug) == 0) return 1;
    }
    return 0;
}

/* Fast presentation reads use a persisted configuration snapshot, not the sync mutex.
 * They must not inspect directories, hash files, or contact the destination. */
static void sb_library(SB* out, const Config* c, int full) {
        int i;
        sb_printf(out, "{\"ok\":true,\"device\":\"%s\",\"count\":%d,\"games\":[",
                  c->device_id, c->game_count);
        for (i = 0; i < c->game_count; i++) {
            if (i) sb_putc(out, ',');
            if (full) sb_game_json(out, &c->games[i], i);
            else { GameMeta empty; memset(&empty, 0, sizeof(empty)); sb_game_data(out, &c->games[i], i, NULL, &empty, c->games[i].path[0] ? SYNC_UNKNOWN : SYNC_UNSET_DIR,0,NULL,0); }
        }
        sb_puts(out, "],\"transport\":\"");
        sb_puts(out, c->transport==TRANSPORT_GDRIVE ? "gdrive" : c->transport ? "rclone" : "folder");
        sb_puts(out, "\",\"remote\":\"");
        {
            char remote_u8[SS_PATH_MAX * 2];
            w_to_u8(c->transport==TRANSPORT_GDRIVE?L"Google Drive / SaveSync_Data/Saves":c->transport ? c->rclone_remote : c->remote, remote_u8, sizeof(remote_u8));
            sb_puts_json(out, remote_u8);
        }
        sb_puts(out, "\",\"rclonePath\":\"");
        {
            char binary[SS_PATH_MAX * 2];
            w_to_u8(c->rclone_path, binary, sizeof(binary)); sb_puts_json(out, binary);
        }
        sb_printf(out, "\",\"interval\":%d,\"autostart\":%s}", c->interval_sec,
                  autostart_enabled() ? "true" : "false");
}

#include <string.h>
#include <stdlib.h>
#include "util.h"

/* ---------- inspection cache: skip the expensive rescan/hash + cloud head when nothing changed ---------- */
#define INSPECT_TTL_100NS (12LL * 3600 * 10000000LL) /* 12h */

static long long inspect_now_100ns(void) {
    FILETIME ft; GetSystemTimeAsFileTime(&ft);
    return ((long long)ft.dwHighDateTime << 32) | (long long)ft.dwLowDateTime;
}

static int inspect_cache_path(const wchar_t* id, wchar_t* out, int cch) {
    wchar_t base[SS_PATH_MAX], dir[SS_PATH_MAX];
    ss_data_dir(base, _countof(base));
    swprintf_s(dir, _countof(dir), L"%ls\\inspect-cache", base);
    ss_ensure_dir(dir);
    return swprintf_s(out, cch, L"%ls\\%ls.json", dir, id) > 0;
}

/* Returns 1 and appends the cached full response to `out` when the local cheap
   signature matches and the entry is fresh. Otherwise 0 (caller does full inspect). */
static int inspect_cache_load(const wchar_t* path, const wchar_t* cur_sig, SB* out) {
    FILE* f = _wfopen(path, L"rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    long len = ftell(f);
    if (len <= 0 || len > 4 * 1024 * 1024) { fclose(f); return 0; }
    rewind(f);
    char* buf = (char*)malloc((size_t)len + 1);
    if (!buf) { fclose(f); return 0; }
    size_t rd = fread(buf, 1, (size_t)len, f);
    fclose(f);
    buf[rd] = 0;
    int ok = 0;
    char* sig_line = strstr(buf, "\nSIG ");
    char* ts_line = strstr(buf, "\nTS ");
    char* resp_line = strstr(buf, "\nRESP ");
    if (sig_line && ts_line && resp_line && ts_line < resp_line) {
        wchar_t cached_sig[160] = { 0 };
        char* s = sig_line + 5;
        char* nl = strchr(s, '\n');
        size_t sn = nl ? (size_t)(nl - s) : strlen(s);
        if (sn >= 159) sn = 159;
        for (size_t i = 0; i < sn; i++) cached_sig[i] = (wchar_t)s[i];
        cached_sig[sn] = 0;
        long long cts = strtoll(ts_line + 4, NULL, 10);
        if (wcscmp(cached_sig, cur_sig) == 0 && inspect_now_100ns() - cts < INSPECT_TTL_100NS) {
            sb_puts(out, resp_line + 6);
            ok = 1;
        }
    }
    free(buf);
    return ok;
}

static void inspect_cache_save(const wchar_t* path, const wchar_t* sig, long long ts, const char* resp, int resp_len) {
    FILE* f = _wfopen(path, L"wb");
    if (!f) return;
    fprintf(f, "v1\nSIG %ls\nTS %lld\nRESP ", sig, ts);
    if (resp_len > 0) fwrite(resp, 1, (size_t)resp_len, f);
    fclose(f);
}

static void api_presentation(const Json* request, const char* command, SB* out) {
    char token[128] = {0}, id[64] = {0};
    int root = json_root(request), index;
    Config* config;
    json_str(request, json_get(request, root, "token"), token, sizeof(token));
    if (!request_token_ok(token)) { sb_puts(out, "{\"ok\":false,\"error\":\"bad token\"}"); return; }
    config = (Config*)malloc(sizeof(Config));
    if (!config || !presentation_config(config)) { free(config); sb_puts(out, "{\"ok\":false,\"error\":\"cannot read config\"}"); return; }
    if (!_stricmp(command, "library")) sb_library(out, config, 0);
    else {
            ScanResult scan; GameMeta meta; SyncStatus status;
            int base = 0, after_base = 0, has_base, hash_ok = 0,remote_revision=0,remote_checked=0;
            char hash[65] = { 0 }, after_hash[65] = { 0 };
            V2Manifest manifest; HANDLE lock;
            memset(&manifest, 0, sizeof(manifest));
            json_str(request, json_get(request, root, "id"), id, sizeof(id));
            index = cfg_find_game(config, id);
            if (index < 0) { free(config); sb_puts(out, "{\"ok\":false,\"error\":\"unknown id\"}"); return; }
            char forcev[8] = { 0 };
            json_str(request, json_get(request, root, "force"), forcev, sizeof(forcev));
            int force = (forcev[0] == '1' || _stricmp(forcev, "true") == 0);
            /* Expensive local IO is read-only and runs outside the engine mutex.
             * A user can sync or use the window while a large save is inspected. */
            has_base = v2_state_read(id, &base, hash, sizeof(hash)) && hash[0];
            scan_dir(config->games[index].path, &scan);
            /* Cheap local signature: file count + size + latest write (+ existence). */
            wchar_t cur_sig[160];
            swprintf_s(cur_sig, _countof(cur_sig), L"%d:%lld:%lu:%lu:%d",
                scan.file_count, scan.bytes, scan.latest_write.dwLowDateTime, scan.latest_write.dwHighDateTime, scan.dir_exists ? 1 : 0);
            wchar_t wid[64];
            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, id, -1, wid, _countof(wid));
            wchar_t cpath[SS_PATH_MAX];
            int have_cache = inspect_cache_path(wid, cpath, _countof(cpath));
            if (!force && have_cache && inspect_cache_load(cpath, cur_sig, out)) {
                v2_free(&manifest);
                free(config);
                return;
            }
            if (has_base && scan.dir_exists) hash_ok = v2_scan(config->games[index].path, &manifest);
            lock = ss_engine_acquire();
            if (!lock) sb_puts(out, "{\"ok\":false,\"error\":\"agent busy\"}");
            else {
                V2Head head; memset(&head,0,sizeof(head));
                if (!state_read_meta(config, id, &meta)) memset(&meta, 0, sizeof(meta));
                status = sync_decide(&scan, &config->games[index], &meta);
                if (has_base && scan.dir_exists&&!recovery_pending(id)) {
                    if (!hash_ok || !v2_state_read(id, &after_base, after_hash, sizeof(after_hash)) || after_base != base || strcmp(hash, after_hash)) status = SYNC_UNKNOWN;
                    else if (v2_head_read(config, id, &head) == 1) {
                        remote_revision=head.revision;
                        if (strcmp(manifest.digest, hash)) status = head.revision!=base?SYNC_CONFLICT:SYNC_NEEDS_UPLOAD;
                        else if (head.revision != base) status = SYNC_NEEDS_DOWNLOAD;
                        else status = SYNC_IN_SYNC;
                    }
                }
                if(!has_base&&!recovery_pending(id)){int rc=v2_head_read(config,id,&head);if(rc<0)status=SYNC_UNKNOWN;else if(head.exists){remote_revision=head.revision;if(scan.dir_exists)status=scan.file_count>0?SYNC_CONFLICT:SYNC_NEEDS_DOWNLOAD;}}
                if(recovery_pending(id)){V2Head checked;int rc=v2_head_read(config,id,&checked);remote_checked=rc>=0;remote_revision=rc==1?checked.revision:0;memset(&head,0,sizeof(head));if(rc==1)head=checked;status=SYNC_CONFLICT;}
                sb_puts(out, "{\"ok\":true,\"game\":");
                sb_game_data(out, &config->games[index], index, &scan, &meta, status,remote_revision,remote_revision>0?&head:NULL,remote_checked||remote_revision>0);
                sb_putc(out, '}');
                if (have_cache) inspect_cache_save(cpath, cur_sig, inspect_now_100ns(), (const char*)out->buf, (int)out->len);
                ss_engine_release(lock);
            }
            v2_free(&manifest);
        }
    free(config);
}

/* --------------------------------------------------------------- commands */

static void api_dispatch_impl(const char* request, int len, SB* out) {
    Json j;
    int root = -1;
    char cmd[32] = { 0 };
    char id[64] = { 0 };
    char token[128] = { 0 };
    char dir[16] = { 0 };
    Config* c = app_config();
    static int g_update_init = 0;
    if (!g_update_init) { update_init(); g_update_init = 1; }

    if (json_parse(&j, request, len) > 0) {
        root = json_root(&j);
        json_str(&j, json_get(&j, root, "cmd"), cmd, sizeof(cmd));
        json_str(&j, json_get(&j, root, "id"), id, sizeof(id));
        json_str(&j, json_get(&j, root, "token"), token, sizeof(token));
        json_str(&j, json_get(&j, root, "dir"), dir, sizeof(dir));
    }

    if (!cmd[0]) {
        sb_puts(out, "{\"ok\":false,\"error\":\"missing cmd\"}");
        if (root >= 0) json_free(&j);
        return;
    }

    if (_stricmp(cmd, "ping") != 0 && !request_token_ok(token)) {
        sb_puts(out, "{\"ok\":false,\"error\":\"bad token\"}");
        if (root >= 0) json_free(&j);
        return;
    }

    if (_stricmp(cmd, "ping") == 0) {
        char pv[64] = { 0 }; w_to_u8(SS_VERSION_CURRENT, pv, sizeof(pv));
        sb_printf(out, "{\"ok\":true,\"app\":\"SaveSync\",\"version\":\"%s\"}", pv);
    } else if (_stricmp(cmd, "version") == 0) {
        char vv[64] = { 0 }; w_to_u8(SS_VERSION_CURRENT, vv, sizeof(vv));
        sb_printf(out, "{\"ok\":true,\"version\":\"%s\"}", vv);
    } else if (!_stricmp(cmd,"game-icon")) {Config* snapshot=(Config*)malloc(sizeof(Config));if(!snapshot||!presentation_config(snapshot))sb_puts(out,"{\"ok\":false}");else{int index=cfg_find_game(snapshot,id);if(index<0)sb_puts(out,"{\"ok\":false}");else media_game_icon(&snapshot->games[index],out);}free(snapshot);
    } else if (!_stricmp(cmd,"play-sound")) {char kind[32]={0};json_str(&j,json_get(&j,root,"kind"),kind,sizeof(kind));sb_printf(out,"{\"ok\":%s}",media_sound(kind)?"true":"false");
    } else if (!_stricmp(cmd,"remove-game")) {int index=cfg_find_game(c,id);Config* next=NULL;if(index<0)sb_puts(out,"{\"ok\":false,\"error\":\"Jogo não encontrado.\"}");else if(!(next=(Config*)malloc(sizeof(Config))))sb_puts(out,"{\"ok\":false,\"error\":\"Sem memória.\"}");else{Game removed=c->games[index];*next=*c;memmove(next->games+index,next->games+index+1,(next->game_count-index-1)*sizeof(Game));next->game_count--;if(cfg_save(next)){*c=*next;guard_reset();events_append("remove",removed.id,removed.name,0);sb_puts(out,"{\"ok\":true}");}else sb_puts(out,"{\"ok\":false,\"error\":\"Não foi possível remover o cadastro.\"}");free(next);}
    } else if (!_stricmp(cmd,"history-cleanup-preview")) {v2_cleanup_preview(c,cfg_find_game(c,id),out);
    } else if (!_stricmp(cmd,"history-cleanup-apply")) {char ticket[80]={0};json_str(&j,json_get(&j,root,"ticket"),ticket,sizeof(ticket));v2_cleanup_apply(c,cfg_find_game(c,id),ticket,out);
    } else if (!_stricmp(cmd,"history-cleanup-discard")) {char ticket[80]={0};json_str(&j,json_get(&j,root,"ticket"),ticket,sizeof(ticket));v2_cleanup_discard(ticket);sb_puts(out,"{\"ok\":true}");
    } else if (!_stricmp(cmd,"conflict-compare")) {conflict_compare(c,cfg_find_game(c,id),out);
    } else if (!_stricmp(cmd,"port-profiles")) {port_profiles_json(out);
    } else if (!_stricmp(cmd,"set-port-profile")) {port_profiles_update(request,len,out);
    } else if (!_stricmp(cmd,"detection-settings")) {detection_json(out);
    } else if (!_stricmp(cmd,"set-detection-settings")) {detection_update(request,len,out);
    } else if (!_stricmp(cmd,"sync-progress")) {progress_json(out);
    } else if (!_stricmp(cmd,"drive-status")) {gdrive_status(out);
    } else if (!_stricmp(cmd,"drive-connect")) {gdrive_connect(out);
    } else if (!_stricmp(cmd,"drive-cancel")) {gdrive_cancel(out);
    } else if (!_stricmp(cmd,"drive-disconnect")) {gdrive_disconnect(out);
    } else if (!_stricmp(cmd,"drive-import")) {char file[SS_PATH_MAX*4]={0};wchar_t selected[SS_PATH_MAX];json_str(&j,json_get(&j,root,"path"),file,sizeof(file));u8_to_w(file,selected,SS_PATH_MAX);gdrive_import(selected,out);
    } else if (!_stricmp(cmd,"preferences")) { preferences_json(out);
    } else if (!_stricmp(cmd,"set-preferences")) { preferences_update(request,len,out);
    } else if (_stricmp(cmd, "interface-theme") == 0) {
        char accent[16]={0};json_str(&j,json_get(&j,root,"accent"),accent,sizeof(accent));
        int ok=tray_theme_save(accent,json_bool(&j,json_get(&j,root,"light"),0),json_bool(&j,json_get(&j,root,"contrast"),0));
        sb_printf(out,"{\"ok\":%s}",ok?"true":"false");
    } else if (_stricmp(cmd, "game-info") == 0) {
        if (id[0]) {
            Config* snapshot = (Config*)malloc(sizeof(Config));
            int index = snapshot && presentation_config(snapshot) ? cfg_find_game(snapshot, id) : -1;
            if (index < 0) sb_puts(out, "{\"ok\":false,\"error\":\"unknown id\"}");
            else if(!catalog_game_info(&snapshot->games[index],out)){char display[128];catalog_display_name(snapshot->games[index].name,display,sizeof(display));gameinfo_get_game(display,snapshot->games[index].exe,snapshot->games[index].steam_id,json_bool(&j,json_get(&j,root,"refresh"),0),out);}
            free(snapshot);
        } else {
            long long steam = json_int(&j, json_get(&j, root, "steamId"), 0);
            if (steam <= 0 || steam > 0xffffffffLL) sb_puts(out, "{\"ok\":false,\"error\":\"Identificação de jogo inválida.\"}");
            else gameinfo_get((unsigned)steam, out);
        }
    } else if (_stricmp(cmd, "list") == 0) {
        sb_library(out, c, 1);
    } else if (_stricmp(cmd, "sync") == 0) {
        if (id[0]) {
            int idx = cfg_find_game(c, id);
            int rc;
            if (idx < 0) { sb_puts(out, "{\"ok\":false,\"error\":\"unknown id\"}"); }
            else {
                int mode = 0;
                if (_stricmp(dir, "upload") == 0) mode = 1;
                else if (_stricmp(dir, "download") == 0) mode = 2;
                if(json_bool(&j,json_get(&j,root,"resolveConflict"),0))rc=mode?sync_resolve(c,idx,mode==1,(int)json_int(&j,json_get(&j,root,"expectedRevision"),0)):SYNC_ONE_CONFLICT;
                else rc = sync_one(c, idx, mode);
                if(rc==SYNC_ONE_CONFLICT){if(recovery_pending(id))sb_puts(out,"{\"ok\":false,\"result\":5,\"error\":\"A recuperação deste PC aguarda uma decisão. Abra os detalhes e compare as versões antes de sincronizar.\"}");else sb_puts(out,"{\"ok\":false,\"result\":5,\"error\":\"As versões local e da nuvem divergiram. Atualize os detalhes e escolha qual save usar.\"}");json_free(&j);return;}
                sb_printf(out, "{\"ok\":%s,\"result\":%d}",
                          (rc != SYNC_ONE_FAILED && rc != SYNC_ONE_SKIPPED) ? "true" : "false", rc);
            }
        } else {
            SyncReport rep = sync_run(c, 0);
            sb_printf(out,
                      "{\"ok\":%s,\"uploaded\":%d,\"downloaded\":%d,\"in_sync\":%d,\"failed\":%d}",
                      rep.failed ? "false" : "true", rep.uploaded, rep.downloaded, rep.in_sync, rep.failed);
        }
        guard_reset();
    } else if (_stricmp(cmd, "history") == 0) {
        V2HistEntry list[V2_MAX_HISTORY];
        int n, i;
        if (!id[0]) { sb_puts(out, "{\"ok\":false,\"error\":\"missing id\"}"); }
        else {
            n = v2_index_read(c, id, list, V2_MAX_HISTORY);
            if(n<0){sb_puts(out,"{\"ok\":false,\"error\":\"Histórico indisponível ou inválido.\"}");json_free(&j);return;}
            sb_printf(out, "{\"ok\":true,\"count\":%d,\"entries\":[", n);
            for (i = 0; i < n; i++) {
                sb_printf(out, "%s{\"revision\":%d,\"device\":\"%s\",\"stamp\":\"%s\",\"bytes\":%lld}",
                          i ? "," : "", list[i].revision, list[i].device, list[i].stamp, list[i].bytes);
            }
            sb_puts(out, "]}");
        }
    } else if (!_stricmp(cmd,"recovery-publish")) {int t=json_get(&j,root,"expectedRevision"),valid=t>=0;long long expected=json_int(&j,t,-1);int at;if(valid){valid=j.toks[t].type==JSMN_PRIMITIVE&&j.toks[t].end>j.toks[t].start&&expected>=0&&expected<=2147483647LL;for(at=j.toks[t].start;valid&&at<j.toks[t].end;at++)if(j.js[at]<'0'||j.js[at]>'9')valid=0;}if(!valid){sb_puts(out,"{\"ok\":false,\"result\":5,\"error\":\"Revisão de comparação inválida. Atualize os detalhes.\"}");}else{int rc=sync_publish_recovery(c,cfg_find_game(c,id),(int)expected);sb_printf(out,"{\"ok\":%s,\"result\":%d",rc==1?"true":"false",rc);if(rc!=1)sb_puts(out,",\"error\":\"Não foi possível publicar a recuperação. Atualize a comparação e confira a conexão.\"");sb_putc(out,'}');}
    } else if (!_stricmp(cmd,"recovery-list")) {restore_recoveries(c,cfg_find_game(c,id),out);
    } else if (!_stricmp(cmd,"import-preview")) {char archive[SS_PATH_MAX*4]={0};wchar_t selected[SS_PATH_MAX]={0};int length,t=json_get(&j,root,"archive");if(t<0||j.toks[t].type!=JSMN_STRING||j.toks[t].end-j.toks[t].start>=(int)sizeof(archive)||(length=json_str(&j,t,archive,sizeof(archive)))<=0||memchr(archive,0,length)||!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,archive,-1,selected,_countof(selected))||!selected[0]||json_get(&j,root,"rev")>=0||json_get(&j,root,"conflict")>=0||json_get(&j,root,"recovery")>=0||json_get(&j,root,"localOnly")>=0)sb_puts(out,"{\"ok\":false,\"error\":\"Escolha somente um ZIP local para importar.\"}");else restore_preview(c,cfg_find_game(c,id),0,NULL,NULL,selected,1,out);
    } else if (!_stricmp(cmd,"restore-preview")) {char recovery[1200]={0},conflict[1200]={0};int local_only=json_bool(&j,json_get(&j,root,"localOnly"),0);int rev=(int)json_int(&j,json_get(&j,root,"rev"),0);json_str(&j,json_get(&j,root,"recovery"),recovery,sizeof(recovery));json_str(&j,json_get(&j,root,"conflict"),conflict,sizeof(conflict));{int t=json_get(&j,root,"localOnly"),valid=1;if(t>=0){int n=j.toks[t].end-j.toks[t].start;valid=j.toks[t].type==JSMN_PRIMITIVE&&((n==4&&!strncmp(j.js+j.toks[t].start,"true",4))||(n==5&&!strncmp(j.js+j.toks[t].start,"false",5)));}if(!valid||((rev>0)+!!recovery[0]+!!conflict[0])!=1)sb_puts(out,"{\"ok\":false,\"error\":\"Escolha uma única cópia e um modo de recuperação válido.\"}");else restore_preview(c,cfg_find_game(c,id),rev,recovery,conflict,NULL,local_only,out);}
    } else if (!_stricmp(cmd,"restore-apply")) {char ticket[80]={0};json_str(&j,json_get(&j,root,"ticket"),ticket,sizeof(ticket));restore_apply(c,cfg_find_game(c,id),ticket,out);guard_reset();
    } else if (!_stricmp(cmd,"restore-discard")) {char ticket[80]={0};json_str(&j,json_get(&j,root,"ticket"),ticket,sizeof(ticket));restore_discard(ticket);sb_puts(out,"{\"ok\":true}");
    } else if (_stricmp(cmd, "restore") == 0) {
        char revs[32] = { 0 };
        int rev, idx;
        if (root >= 0) json_str(&j, json_get(&j, root, "rev"), revs, sizeof(revs));
        rev = revs[0] ? atoi(revs) : (int)json_int(&j, json_get(&j, root, "rev"), 0);
        idx = cfg_find_game(c, id);
        if (idx < 0 || rev <= 0) {
            sb_puts(out, "{\"ok\":false,\"error\":\"bad id or rev\"}");
        } else {
            int ok = sync_restore(c, idx, rev);
            if (ok) sb_puts(out, "{\"ok\":true,\"result\":1}");
            else sb_puts(out, "{\"ok\":false,\"error\":\"restore failed; see log and recovery copies\"}");
        }
    } else if (_stricmp(cmd, "configure") == 0) {
        Config* next = (Config*)malloc(sizeof(Config));
        char transport[16] = {0}, remote[SS_PATH_MAX * 2] = {0}, binary[SS_PATH_MAX * 2] = {0};
        int interval = (int)json_int(&j, json_get(&j, root, "interval"), c->interval_sec);
        json_str(&j, json_get(&j, root, "transport"), transport, sizeof(transport));
        json_str(&j, json_get(&j, root, "remote"), remote, sizeof(remote));
        json_str(&j, json_get(&j, root, "rclonePath"), binary, sizeof(binary));
        if (!next || (!remote[0] && strcmp(transport,"gdrive")) || interval < 10 || interval > 86400 ||
            (strcmp(transport, "folder") && strcmp(transport, "rclone") && strcmp(transport,"gdrive"))) {
            sb_puts(out, "{\"ok\":false,\"error\":\"invalid destination, transport or interval (10-86400 seconds)\"}");
        } else {
            *next = *c;
            next->transport = !strcmp(transport,"gdrive")?TRANSPORT_GDRIVE:!strcmp(transport, "rclone");
            next->interval_sec = interval;
            if (next->transport==TRANSPORT_RCLONE) u8_to_w(remote, next->rclone_remote, SS_PATH_MAX);
            else if(next->transport==TRANSPORT_FOLDER)u8_to_w(remote, next->remote, SS_PATH_MAX);
            u8_to_w(binary, next->rclone_path, SS_PATH_MAX);
            if(next->transport==TRANSPORT_GDRIVE&&!gdrive_ready())sb_puts(out,"{\"ok\":false,\"error\":\"Conecte sua conta Google antes de salvar o destino.\"}");
            else if (cfg_save(next)) { *c = *next; sb_puts(out, "{\"ok\":true}"); }
            else sb_puts(out, "{\"ok\":false,\"error\":\"cannot save config\"}");
        }
        free(next);
    } else if (_stricmp(cmd, "probe") == 0) {
        wchar_t message[600];
        char text[1800];
        int ok = transport_probe(c, message, 600);
        w_to_u8(message, text, sizeof(text));
        sb_printf(out, "{\"ok\":%s,\"message\":\"", ok ? "true" : "false");
        sb_puts_json(out, text); sb_puts(out, "\"}");
    } else if (_stricmp(cmd, "set-auto") == 0) {
        int idx = cfg_find_game(c, id);
        int previous = idx >= 0 ? c->games[idx].auto_sync : 0;
        char value[8] = { 0 };
        if (root >= 0) json_str(&j, json_get(&j, root, "value"), value, sizeof(value));
        if (idx < 0) {
            sb_puts(out, "{\"ok\":false,\"error\":\"unknown id\"}");
        } else {
            if (!value[0]) c->games[idx].auto_sync = 1;
            else c->games[idx].auto_sync = (_stricmp(value, "true") == 0);
            if (!cfg_save(c)) {
                c->games[idx].auto_sync = previous;
                sb_puts(out, "{\"ok\":false,\"error\":\"cannot save config\"}");
                json_free(&j); return;
            }
            sb_printf(out, "{\"ok\":true,\"auto\":%s}",
                      c->games[idx].auto_sync ? "true" : "false");
        }
    } else if (_stricmp(cmd, "set-autostart") == 0) {
        char value[8] = { 0 };
        if (root >= 0) json_str(&j, json_get(&j, root, "value"), value, sizeof(value));
        if (!value[0] && root >= 0) json_str(&j, json_get(&j, root, "id"), value, sizeof(value));
        {
            int on = (_stricmp(value, "true") == 0);
            if (autostart_set(on)) {
                sb_printf(out, "{\"ok\":true,\"autostart\":%s}", on ? "true" : "false");
            } else {
                sb_puts(out, "{\"ok\":false,\"error\":\"registro inacessivel\"}");
            }
        }
    } else if (_stricmp(cmd, "add") == 0 || _stricmp(cmd, "update-game") == 0) {
        char name[128] = {0}, path[SS_PATH_MAX * 4] = {0}, exe[SS_PATH_MAX * 4] = {0};
        char new_id[64] = {0};
        wchar_t local[SS_PATH_MAX] = {0};
        int editing = _stricmp(cmd, "update-game") == 0;
        int idx = editing ? cfg_find_game(c, id) : -1;
        int at = json_get(&j, root, "autoSync");
        int automatic = json_bool(&j, at, (int)json_int(&j, at, editing && idx >= 0 ? c->games[idx].auto_sync : 1));
        unsigned steam = (unsigned)json_int(&j, json_get(&j, root, "steamId"), editing && idx >= 0 ? c->games[idx].steam_id : 0);
        const char* leaf;
        int valid, i, duplicate = -1;
        Config* next = NULL;
        json_str(&j, json_get(&j, root, "name"), name, sizeof(name));
        json_str(&j, json_get(&j, root, "path"), path, sizeof(path));
        json_str(&j, json_get(&j, root, "exe"), exe, sizeof(exe));
        /* Reject truncated strings rather than persist a different save location. */
        valid = json_get(&j, root, "name") >= 0 && json_get(&j, root, "path") >= 0;
        if (valid) {
            int nt = json_get(&j, root, "name"), pt = json_get(&j, root, "path"), et = json_get(&j, root, "exe");
            valid = j.toks[nt].end - j.toks[nt].start < sizeof(name) &&
                    j.toks[pt].end - j.toks[pt].start < sizeof(path) &&
                    (et < 0 || j.toks[et].end - j.toks[et].start < sizeof(exe));
        }
        { size_t n = strlen(name); while (n && name[n-1] == ' ') name[--n] = 0; }
        while (name[0] == ' ') memmove(name, name+1, strlen(name));
        if(editing&&idx>=0){char shown[128];catalog_display_name(c->games[idx].name,shown,sizeof(shown));if(!strcmp(name,shown))strcpy_s(name,sizeof(name),c->games[idx].name);}
        app_slug(name,new_id,sizeof(new_id));

        leaf = exe;
        for (i = 0; exe[i]; i++) if (exe[i] == '\\' || exe[i] == '/') leaf = exe + i + 1;
        valid = valid && strlen(leaf) < sizeof(c->games[0].exe);
        if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, local, SS_PATH_MAX)) valid = 0;
        for (i = 0; local[i]; i++) if (local[i] == L'/') local[i] = L'\\';
        { size_t n = wcslen(local); while (n > 3 && local[n-1] == L'\\') local[--n] = 0; }
        if (!((local[0] && local[1] == L':' && local[2] == L'\\') || (local[0] == L'\\' && local[1] == L'\\'))) valid = 0;
        int slug_collision=0;for(int q=0;q<c->game_count;q++)if(!editing&&!strcmp(c->games[q].id,new_id)&&_wcsicmp(c->games[q].path,local))slug_collision=1;
        if(!editing&&valid&&slug_collision){Sha256 sha;unsigned char bytes[32];char hex[65],prefix[48];wchar_t folded[SS_PATH_MAX];const wchar_t* tail=local+wcslen(local);int parts=0;while(tail>local){tail--;if(*tail==L'\\'&&++parts==4){tail++;break;}}wcscpy_s(folded,SS_PATH_MAX,tail);CharLowerBuffW(folded,(DWORD)wcslen(folded));sha256_init(&sha);sha256_update(&sha,name,strlen(name));sha256_update(&sha,folded,wcslen(folded)*sizeof(wchar_t));sha256_final(&sha,bytes);sha256_hex(bytes,hex,sizeof(hex));app_slug(name,prefix,sizeof(prefix));_snprintf_s(new_id,sizeof(new_id),_TRUNCATE,"%.46s-%.16s",prefix,hex);}
        for (i = 0; i < c->game_count; i++) {
            if (i == idx) continue;
            if ((!editing && strcmp(c->games[i].id, new_id) == 0) ||
                _wcsicmp(c->games[i].path, local) == 0) { duplicate = i; break; }
        }
        if (editing && idx < 0) sb_puts(out, "{\"ok\":false,\"error\":\"Jogo não encontrado.\"}");
        else if (!valid || !name[0] || !new_id[0] || !ss_dir_exists(local))
            sb_puts(out, "{\"ok\":false,\"error\":\"Informe um nome válido e uma pasta de saves existente, com caminho completo.\"}");
        else if (duplicate >= 0) {
            char shown[128];catalog_display_name(c->games[duplicate].name,shown,sizeof(shown));
            if (!editing && (!_stricmp(c->games[duplicate].name,name)||!_stricmp(shown,name)) && _wcsicmp(c->games[duplicate].path,local)==0)
                sb_printf(out, "{\"ok\":true,\"already\":true,\"id\":\"%s\"}", c->games[duplicate].id);
            else sb_puts(out, "{\"ok\":false,\"error\":\"Nome ou pasta já cadastrados. Edite o jogo existente na adição rápida.\"}");
        } else if (!editing && c->game_count >= SS_MAX_GAMES)
            sb_puts(out, "{\"ok\":false,\"error\":\"Limite de jogos atingido.\"}");
        else if (!(next = (Config*)malloc(sizeof(Config)))) sb_puts(out, "{\"ok\":false,\"error\":\"Sem memória.\"}");
        else {
            Game* g;
            *next = *c;
            if (!editing) idx = next->game_count++;
            g = &next->games[idx];
            if (!editing) { memset(g, 0, sizeof(*g)); strcpy_s(g->id, sizeof(g->id), new_id); }
            strcpy_s(g->name, sizeof(g->name), name);
            strcpy_s(g->exe, sizeof(g->exe), leaf);
            wcscpy_s(g->path, SS_PATH_MAX, local);
            g->steam_id = steam;
            g->auto_sync = automatic != 0;
            if (cfg_save(next)) {
                *c = *next;
                {char installation[SS_PATH_MAX*4]={0};json_str(&j,json_get(&j,root,"installPath"),installation,sizeof(installation));media_remember_executable(g,exe,installation);}
                guard_reset();
                events_append(editing ? "edit" : "add", g->id, g->name, 0);
                sb_printf(out, "{\"ok\":true,\"id\":\"%s\",\"updated\":%s,\"count\":%d}", g->id, editing ? "true" : "false", c->game_count);
            } else sb_puts(out, "{\"ok\":false,\"error\":\"Não foi possível salvar a configuração.\"}");
            free(next);
        }
    } else if (_stricmp(cmd, "timeline") == 0) {        sb_puts(out, "{\"ok\":true,\"events\":[");
        events_timeline(60, out);
        sb_puts(out, "]}");
    } else if (_stricmp(cmd, "detect") == 0 || _stricmp(cmd, "suggest") == 0) {
        wchar_t mpath[SS_PATH_MAX];
        Suggestion* s = (Suggestion*)calloc(128, sizeof(Suggestion));
        int n = 0, i;
        app_manifest_path(mpath, SS_PATH_MAX);
        if (s && ss_file_exists(mpath)) {
            if (_stricmp(cmd, "suggest") == 0) {
                char query[128] = {0};
                json_str(&j, json_get(&j, root, "query"), query, sizeof(query));
                n = manifest_search(mpath, query, s, 12);
            } else if(json_get(&j,root,"root")>=0)n=0;else n = manifest_detect(mpath, s, 128, json_bool(&j, json_get(&j, root, "includeExisting"), 0) ? NULL : api_taken);
        } else n = -1;
        if(!_stricmp(cmd,"detect")&&s){char directory[SS_PATH_MAX*4]={0};wchar_t selected[SS_PATH_MAX]={0};int from=json_get(&j,root,"root"),port_count;Suggestion* portable=(Suggestion*)calloc(128,sizeof(Suggestion));
            if(from>=0){json_str(&j,from,directory,sizeof(directory));if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,directory,-1,selected,SS_PATH_MAX)||!ss_dir_exists(selected)||!((selected[1]==L':'&&(selected[2]==L'\\'||selected[2]==L'/'))||(selected[0]==L'\\'&&selected[1]==L'\\'))){free(portable);free(s);sb_puts(out,"{\"ok\":false,\"error\":\"Escolha uma pasta de instalação existente, com caminho completo.\"}");json_free(&j);return;}n=0;}
            port_count=portable?ports_detect_ex(selected[0]?selected:NULL,portable,128,json_bool(&j,json_get(&j,root,"includeExisting"),0)?NULL:api_taken,json_bool(&j,json_get(&j,root,"includeIncomplete"),0)):-1;
            if(port_count>0){int total=port_count,catalog=n>0?n:0,k,p;for(k=0;k<catalog&&total<128;k++){int duplicate=0;for(p=0;p<total;p++)if(!_wcsicmp(portable[p].path,s[k].path)){duplicate=1;break;}if(!duplicate)portable[total++]=s[k];}memcpy(s,portable,total*sizeof(Suggestion));n=total;}
            free(portable);
        }
        if (n < 0) {
            free(s);
            sb_puts(out, "{\"ok\":false,\"error\":\"Catálogo de jogos ausente ou inválido. O cadastro manual continua disponível.\"}");
            json_free(&j); return;
        }
        sb_printf(out, "{\"ok\":true,\"count\":%d,\"found\":[", n < 0 ? 0 : n);
        for (i = 0; i < n && i < 128; i++) {
            sb_printf(out, "%s{\"name\":\"", i ? "," : "");
            {char display[128];catalog_display_name(s[i].name,display,sizeof(display));sb_puts_json(out,display);}
            sb_puts(out, "\",\"exe\":\"");
            sb_puts_json(out, s[i].exe);
            sb_puts(out, "\",\"steamId\":");
            sb_printf(out, "%u", s[i].steam_id);
            sb_puts(out, ",\"path\":\"");
            {
                char path_u8[SS_PATH_MAX * 2];
                w_to_u8(s[i].path, path_u8, sizeof(path_u8));
                sb_puts_json(out, path_u8);
            }
            sb_puts(out, "\",\"source\":\"");sb_puts_json(out,s[i].source[0]?s[i].source:"Catálogo");sb_puts(out,"\",\"kind\":\"");sb_puts_json(out,s[i].kind[0]?s[i].kind:"catalog");sb_puts(out,"\",\"needsPath\":");sb_puts(out,s[i].needs_path?"true":"false");sb_puts(out,",\"installPath\":\"");{char installation[SS_PATH_MAX*4];w_to_u8(s[i].install_path,installation,sizeof(installation));sb_puts_json(out,installation);}sb_puts(out,"\"}");
        }
        sb_putc(out,']');if(!_stricmp(cmd,"detect"))ports_report(out);sb_putc(out,'}');
        if (n > 0 && _stricmp(cmd, "detect") == 0) events_append("detect", "", "", n);
        free(s);
    } else if (_stricmp(cmd, "pick-file") == 0 || _stricmp(cmd, "pick-folder") == 0) {
        wchar_t selected[SS_PATH_MAX] = {0};
        int result = webui_pick_path(_stricmp(cmd, "pick-folder") == 0 ? (json_bool(&j,json_get(&j,root,"installation"),0)?2:1) : (json_bool(&j,json_get(&j,root,"zip"),0)?4:json_bool(&j,json_get(&j,root,"json"),0)?3:0), selected, SS_PATH_MAX);
        if (result > 0) {
            char u8[SS_PATH_MAX * 4];
            w_to_u8(selected, u8, sizeof(u8));
            sb_puts(out, "{\"ok\":true,\"path\":\""); sb_puts_json(out, u8); sb_puts(out, "\"}");
        } else if (!result) sb_puts(out, "{\"ok\":true,\"cancelled\":true,\"path\":\"\"}");
        else sb_puts(out, "{\"ok\":false,\"error\":\"Não foi possível abrir o seletor. Use a janela do SaveSync ou digite o caminho.\"}");
    } else if (_stricmp(cmd, "window-minimize") == 0) { webui_minimize(); sb_puts(out, "{\"ok\":true}");
    } else if (_stricmp(cmd, "window-maximize") == 0) { webui_maximize(); sb_puts(out, "{\"ok\":true}");
    } else if (_stricmp(cmd, "window-close") == 0) { webui_close(); sb_puts(out, "{\"ok\":true}");
    } else if (_stricmp(cmd, "window-start-drag") == 0) { webui_start_drag(); sb_puts(out, "{\"ok\":true}");
    } else if (_stricmp(cmd, "update-check") == 0) {
        UpdateInfo info;
        int ok = update_check(SS_VERSION_CURRENT, &info);
        if (!ok) {
            char err[SS_PATH_MAX * 4];
            w_to_u8(info.error, err, sizeof(err));
            sb_puts(out, "{\"ok\":false,\"error\":\""); sb_puts_json(out, err); sb_puts(out, "\"}");
        } else {
            char latest[128] = { 0 }, date[128] = { 0 }, url[2048] = { 0 };
            w_to_u8(info.latest, latest, sizeof(latest));
            w_to_u8(info.date, date, sizeof(date));
            w_to_u8(info.url, url, sizeof(url));
            sb_printf(out, "{\"ok\":true,\"update\":%s,\"current\":\"%s\",\"latest\":\"%s\",\"date\":\"%s\",\"url\":\"%s\"}",
                info.latest[0] ? "true" : "false", SS_VERSION_CURRENT, latest, date, url);
            g_pending = info;
            g_pending_valid = 1;
        }
    } else if (_stricmp(cmd, "update-start") == 0) {
        if (!g_pending_valid) { sb_puts(out, "{\"ok\":false,\"error\":\"Verifique se há atualizações antes de começar.\"}"); }
        else if (!update_start_download(&g_pending)) { sb_puts(out, "{\"ok\":false,\"error\":\"Não foi possível iniciar o download.\"}"); }
        else sb_puts(out, "{\"ok\":true,\"state\":\"downloading\"}");
    } else if (_stricmp(cmd, "update-status") == 0) {
        UpdateInfo st;
        update_status(&st);
        char path[SS_PATH_MAX * 4] = { 0 }, err[SS_PATH_MAX * 4] = { 0 };
        w_to_u8(st.path, path, sizeof(path));
        w_to_u8(st.error, err, sizeof(err));
        sb_printf(out, "{\"ok\":true,\"state\":%d,\"progress\":%.4f,\"path\":\"%s\",\"error\":\"%s\"}",
            st.state, st.progress, path, err);
    } else if (_stricmp(cmd, "update-install") == 0) {
        wchar_t exe[SS_PATH_MAX], dir[SS_PATH_MAX];
        GetModuleFileNameW(NULL, exe, SS_PATH_MAX);
        wcscpy_s(dir, _countof(dir), exe);
        for (int i = (int)wcslen(dir) - 1; i >= 0; i--) if (dir[i] == L'\\' || dir[i] == L'/') { dir[i] = 0; break; }
        if (!update_install_current(dir)) {
            wchar_t err[SS_PATH_MAX * 4] = { 0 };
            update_last_error(err, _countof(err));
            char u8[SS_PATH_MAX * 8];
            w_to_u8(err, u8, sizeof(u8));
            sb_puts(out, "{\"ok\":false,\"error\":\""); sb_puts_json(out, u8); sb_puts(out, "\"}");
        } else sb_puts(out, "{\"ok\":true,\"restart\":true}");
    } else if (_stricmp(cmd, "update-install-file") == 0) {
        char zip_u8[SS_PATH_MAX * 4] = { 0 };
        json_str(&j, json_get(&j, root, "zip"), zip_u8, sizeof(zip_u8));
        if (!zip_u8[0]) { sb_puts(out, "{\"ok\":false,\"error\":\"Informe o caminho do pacote .zip.\"}"); }
        else {
            wchar_t zip_w[SS_PATH_MAX * 4];
            if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, zip_u8, -1, zip_w, _countof(zip_w)) || !zip_w[0]) {
                sb_puts(out, "{\"ok\":false,\"error\":\"Caminho do pacote inválido.\"}");
            } else {
                wchar_t exe[SS_PATH_MAX], dir[SS_PATH_MAX];
                GetModuleFileNameW(NULL, exe, SS_PATH_MAX);
                wcscpy_s(dir, _countof(dir), exe);
                for (int i = (int)wcslen(dir) - 1; i >= 0; i--) if (dir[i] == L'\\' || dir[i] == L'/') { dir[i] = 0; break; }
                if (!update_install(zip_w, dir)) {
                    wchar_t err[SS_PATH_MAX * 4] = { 0 };
                    update_last_error(err, _countof(err));
                    char u8[SS_PATH_MAX * 8];
                    w_to_u8(err, u8, sizeof(u8));
                    sb_puts(out, "{\"ok\":false,\"error\":\""); sb_puts_json(out, u8); sb_puts(out, "\"}");
                } else sb_puts(out, "{\"ok\":true,\"restart\":true}");
            }
        }
    } else {
        sb_puts(out, "{\"ok\":false,\"error\":\"unknown cmd\"}");
    }

    if (root >= 0) json_free(&j);
}

/* ------------------------------------------------------------ pipe server */

static HANDLE g_api_thread = NULL;
static volatile int g_api_running = 0;

static volatile LONG g_api_clients = 0;
static DWORD WINAPI api_client(LPVOID parameter) {
    HANDLE pipe = (HANDLE)parameter;
    char* req = (char*)malloc(API_MAX_REQ);
    if (req) {
        DWORD got = 0, wrote = 0; SB reply;
        if (ReadFile(pipe, req, API_MAX_REQ - 1, &got, NULL)) {
            req[got] = 0; sb_init(&reply);
            api_dispatch(req, (int)got, &reply);
            if (reply.ok && reply.buf) WriteFile(pipe, reply.buf, (DWORD)reply.len, &wrote, NULL);
            else { const char* error = "{\"ok\":false,\"error\":\"dispatch failed\"}"; WriteFile(pipe, error, (DWORD)strlen(error), &wrote, NULL); }
            sb_free(&reply);
        }
        free(req);
    }
    FlushFileBuffers(pipe); DisconnectNamedPipe(pipe); CloseHandle(pipe);
    InterlockedDecrement(&g_api_clients);
    return 0;
}
static DWORD WINAPI api_thread(LPVOID param) {
    (void)param;
    while (g_api_running) {
        SECURITY_ATTRIBUTES sa;PSECURITY_DESCRIPTOR descriptor=NULL;HANDLE pipe;
        if(!ss_private_security(&sa,&descriptor)){LOGE("api: private pipe permissions unavailable");return 0;}
        pipe = CreateNamedPipeW(API_PIPE, PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, PIPE_UNLIMITED_INSTANCES,
            API_MAX_REPLY, API_MAX_REQ, 2, &sa);
        LocalFree(descriptor);
        BOOL connected;
        if (pipe == INVALID_HANDLE_VALUE) { Sleep(1000); continue; }
        connected = ConnectNamedPipe(pipe, NULL) ? TRUE : GetLastError() == ERROR_PIPE_CONNECTED;
        if (connected && g_api_running) {
            LONG clients = InterlockedIncrement(&g_api_clients);
            HANDLE worker = clients <= 16 ? CreateThread(NULL, 0, api_client, pipe, 0, NULL) : NULL;
            if (worker) { CloseHandle(worker); continue; }
            InterlockedDecrement(&g_api_clients);
        }
        DisconnectNamedPipe(pipe); CloseHandle(pipe);
    }
    return 0;
}

void api_start(void) {
    if (g_api_thread) return;
    api_publish_config(app_config());
    g_api_running = 1;
    g_api_thread = CreateThread(NULL, 0, api_thread, NULL, 0, NULL);
    LOGI("api: named pipe listening on %ls", API_PIPE);
}

void api_stop(void) {
    if (!g_api_thread) return;
    g_api_running = 0;
    /* unblock ConnectNamedPipe by connecting to ourselves */
    {
        HANDLE h = CreateFileW(API_PIPE, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
    WaitForSingleObject(g_api_thread, 2000);
    CloseHandle(g_api_thread);
    g_api_thread = NULL;
}

void api_dispatch(const char* request, int len, SB* out) {
    if(!ss_api_request_ok(request,len)){sb_puts(out,"{\"ok\":false,\"error\":\"invalid request\"}");return;}
    /* A native dialog can stay open indefinitely; never hold the sync mutex. */
    Json request_json;
    if (json_parse(&request_json, request, len) > 0) {
        char command[32] = {0};
        json_str(&request_json, json_get(&request_json, json_root(&request_json), "cmd"), command, sizeof(command));
        if (!_stricmp(command, "library") || !_stricmp(command, "inspect-game")) {
            api_presentation(&request_json, command, out); json_free(&request_json); return;
        }
        json_free(&request_json);
        if (!_stricmp(command,"game-icon") || !_stricmp(command,"play-sound") || !_stricmp(command,"port-profiles") || !_stricmp(command,"detection-settings") || !_stricmp(command,"sync-progress") || !_strnicmp(command,"drive-",6) || !_stricmp(command, "ping") || !_stricmp(command, "pick-folder") || !_stricmp(command, "pick-file") || !_stricmp(command, "game-info") || !_stricmp(command,"interface-theme") || !_stricmp(command,"preferences") || !_stricmp(command,"set-preferences")) {
            api_dispatch_impl(request, len, out); return;
        }
    }
    HANDLE lock = ss_engine_acquire();
    if (!lock) { sb_puts(out, "{\"ok\":false,\"error\":\"agent busy\"}"); return; }
    api_dispatch_impl(request, len, out);
    ss_engine_release(lock);
}
