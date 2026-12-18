#include "sync.h"
#include "media.h"
#include "restore.h"
#include "progress.h"
#include "preferences.h"
#include "api.h"
#include "util.h"
#include "json.h"
#include "zip.h"
#include "transport.h"
#include "v2.h"
#include "app.h"
#include "events.h"
#include "guard.h"
#include "process.h"

#include <stdlib.h>
#include <string.h>

/* --------------------------------------------------------------- data model */

/* ------------------------------------------------------------------ helpers */

static char* read_all_u8(const wchar_t* path, int* out_len) {
    FILE* f = _wfopen(path, L"rb");
    long n;
    char* buf;
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    n = ftell(f);
    if (n < 0) { fclose(f); return NULL; }
    rewind(f);
    buf = (char*)malloc((size_t)n + 1);
    if (!buf) { fclose(f); return NULL; }
    if (n > 0 && fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); fclose(f); return NULL; }
    buf[n] = 0;
    fclose(f);

    /* tolerate a UTF-8 BOM (editors and PowerShell like to add one) */
    if (n >= 3 && (unsigned char)buf[0] == 0xEF && (unsigned char)buf[1] == 0xBB &&
        (unsigned char)buf[2] == 0xBF) {
        memmove(buf, buf + 3, (size_t)(n - 3) + 1);
        n -= 3;
    }

    if (out_len) *out_len = (int)n;
    return buf;
}

static int write_all_u8(const wchar_t* path, const char* data, int len) {
    wchar_t parent[SS_PATH_MAX];
    wchar_t* slash;
    FILE* f;
    int ok;

    wcscpy_s(parent, SS_PATH_MAX, path);
    slash = wcsrchr(parent, L'\\');
    if (slash) { *slash = 0; ss_ensure_dir(parent); }

    f = _wfopen(path, L"wb");
    if (!f) { LOGE("cannot write %ls", path); return 0; }
    ok = (len == 0) || (fwrite(data, 1, (size_t)len, f) == (size_t)len);
    if (fclose(f) != 0) ok = 0;
    return ok;
}

static void meta_set_times(GameMeta* m, const FILETIME* lwt, const FILETIME* lst) {
    if (lwt) { m->last_write = *lwt; m->has_last_write = 1; }
    if (lst) { m->last_sync = *lst; m->has_last_sync = 1; }
}

static void meta_from_json_entry(const Json* j, int tok, GameMeta* m) {
    int v;
    char tmp[64];

    memset(m, 0, sizeof(*m));

    v = json_get(j, tok, "id");  json_str(j, v, m->id, sizeof(m->id));
    v = json_get(j, tok, "b");   json_str(j, v, m->name, sizeof(m->name));
    v = json_get(j, tok, "as");  m->auto_sync = json_bool(j, v, 0);
    v = json_get(j, tok, "lsf"); json_str(j, v, m->last_synced_from, sizeof(m->last_synced_from));
    v = json_get(j, tok, "sb");  m->storage_bytes = json_int(j, v, 0);
    v = json_get(j, tok, "mlgb"); m->max_local_backups = (int)json_int(j, v, 0);

    v = json_get(j, tok, "lwt");
    if (json_str(j, v, tmp, sizeof(tmp)) > 0) m->has_last_write = ft_parse_iso8601(tmp, &m->last_write);
    v = json_get(j, tok, "lst");
    if (json_str(j, v, tmp, sizeof(tmp)) > 0) m->has_last_sync = ft_parse_iso8601(tmp, &m->last_sync);

    /* keep the original text so foreign entries survive a rewrite untouched */
    if (tok >= 0 && tok < j->ntoks) {
        int len = j->toks[tok].end - j->toks[tok].start;
        if (len > 0 && len < (int)sizeof(m->raw)) {
            memcpy(m->raw, j->js + j->toks[tok].start, (size_t)len);
            m->raw[len] = 0;
            m->have_raw = 1;
        }
    }
}

static void sb_put_meta_object(SB* sb, const GameMeta* m, const Game* g, const char* device_id) {
    char iso[64];
    char path_u8[SS_PATH_MAX * 2];

    sb_puts(sb, "{\"id\":\"");       sb_puts_json(sb, m->id);
    sb_puts(sb, "\",\"b\":\"");      sb_puts_json(sb, m->name[0] ? m->name : (g ? g->name : m->id));
    sb_printf(sb, "\",\"as\":%s", (m->auto_sync || (g && g->auto_sync)) ? "true" : "false");

    if (g && g->path[0]) {
        w_to_u8(g->path, path_u8, sizeof(path_u8));
        sb_puts(sb, ",\"sl\":{\"");
        sb_puts_json(sb, device_id);
        sb_puts(sb, "\":\"");
        sb_puts_json(sb, path_u8);
        sb_puts(sb, "\"}");
    }

    if (m->last_synced_from[0]) {
        sb_puts(sb, ",\"lsf\":\"");
        sb_puts_json(sb, m->last_synced_from);
        sb_putc(sb, '"');
    }
    if (m->has_last_sync) {
        ft_to_iso8601(&m->last_sync, iso, sizeof(iso));
        sb_puts(sb, ",\"lst\":\""); sb_puts(sb, iso); sb_putc(sb, '"');
    }
    if (m->has_last_write) {
        ft_to_iso8601(&m->last_write, iso, sizeof(iso));
        sb_puts(sb, ",\"lwt\":\""); sb_puts(sb, iso); sb_putc(sb, '"');
    }
    sb_printf(sb, ",\"sb\":%lld", m->storage_bytes);
    if (m->max_local_backups > 0) sb_printf(sb, ",\"mlgb\":%d", m->max_local_backups);
    sb_putc(sb, '}');
}

/* ------------------------------------------------------------------- config */

int cfg_load(Config* c) {
    wchar_t dir[SS_PATH_MAX], path[SS_PATH_MAX];
    char* text;
    Json j;
    int root, games, i, n;

    memset(c, 0, sizeof(*c));
    c->interval_sec = 120;
    ss_data_dir(dir, SS_PATH_MAX);
    ss_path_join(dir, L"config.json", path, SS_PATH_MAX);

    text = read_all_u8(path, NULL);
    if (!text) return 0; /* missing: caller may create a default */
    if (json_parse(&j, text, (int)strlen(text)) <= 0) {
        free(text);
        return -1; /* present but unreadable: never overwrite it silently */
    }

    root = json_root(&j);
    if (root >= 0) {
        int v = json_get(&j, root, "device_id");
        json_str(&j, v, c->device_id, sizeof(c->device_id));

        v = json_get(&j, root, "interval_sec");
        c->interval_sec = (int)json_int(&j, v, 120);
        if (c->interval_sec < 10 || c->interval_sec > 86400) c->interval_sec = 120;

        v = json_get(&j, root, "remote_path");
        {
            char tmp[SS_PATH_MAX * 2];
            if (json_str(&j, v, tmp, sizeof(tmp)) > 0) u8_to_w(tmp, c->remote, SS_PATH_MAX);
        }

        v = json_get(&j, root, "transport");
        {
            char tmp[32];
            if (json_str(&j, v, tmp, sizeof(tmp)) > 0 && _stricmp(tmp, "rclone") == 0)
                c->transport = 1;
            else if(_stricmp(tmp,"gdrive")==0)c->transport=2;
        }
        v = json_get(&j, root, "rclone_remote");
        {
            char tmp[SS_PATH_MAX * 2];
            if (json_str(&j, v, tmp, sizeof(tmp)) > 0)
                u8_to_w(tmp, c->rclone_remote, SS_PATH_MAX);
        }
        v = json_get(&j, root, "rclone_path");
        {
            char tmp[SS_PATH_MAX * 2];
            if (json_str(&j, v, tmp, sizeof(tmp)) > 0)
                u8_to_w(tmp, c->rclone_path, SS_PATH_MAX);
        }

        games = json_get(&j, root, "games");
        n = json_len(&j, games);
        for (i = 0; i < n && c->game_count < SS_MAX_GAMES; i++) {
            int gt = json_at(&j, games, i);
            Game* g = &c->games[c->game_count];
            char tmp[SS_PATH_MAX * 2];
            memset(g, 0, sizeof(*g));
            json_str(&j, json_get(&j, gt, "id"), g->id, sizeof(g->id));
            json_str(&j, json_get(&j, gt, "name"), g->name, sizeof(g->name));
            g->auto_sync = json_bool(&j, json_get(&j, gt, "auto"), 1);
            json_str(&j, json_get(&j, gt, "exe"), g->exe, sizeof(g->exe));
            g->steam_id = (unsigned)json_int(&j, json_get(&j, gt, "steam_id"), 0);
            if (json_str(&j, json_get(&j, gt, "path"), tmp, sizeof(tmp)) > 0)
                u8_to_w(tmp, g->path, SS_PATH_MAX);
            if (g->id[0]) c->game_count++;
        }
    }

    json_free(&j);
    free(text);
    if(c->transport==2)return 1;
    if (c->transport == 1) return c->rclone_remote[0] ? 1 : -1;
    return c->remote[0] ? 1 : -1; /* no remote configured == unusable */
}

int cfg_save(const Config* c) {
    SB sb;
    wchar_t dir[SS_PATH_MAX], path[SS_PATH_MAX];
    char path_u8[SS_PATH_MAX * 2];
    int i, ok;

    sb_init(&sb);
    sb_puts(&sb, "{\n  \"device_id\": \"");  sb_puts_json(&sb, c->device_id);
    sb_puts(&sb, "\",\n  \"interval_sec\": "); sb_printf(&sb, "%d", c->interval_sec);

    w_to_u8(c->remote, path_u8, sizeof(path_u8));
    sb_puts(&sb, ",\n  \"transport\": \"");
    sb_puts(&sb, c->transport==2 ? "gdrive" : c->transport ? "rclone" : "folder");
    sb_puts(&sb, "\",\n  \"remote_path\": \""); sb_puts_json(&sb, path_u8);

    w_to_u8(c->rclone_remote, path_u8, sizeof(path_u8));
    sb_puts(&sb, "\",\n  \"rclone_remote\": \""); sb_puts_json(&sb, path_u8);

    w_to_u8(c->rclone_path, path_u8, sizeof(path_u8));
    sb_puts(&sb, "\",\n  \"rclone_path\": \""); sb_puts_json(&sb, path_u8);

    sb_puts(&sb, "\",\n  \"games\": [\n");
    for (i = 0; i < c->game_count; i++) {
        const Game* g = &c->games[i];
        w_to_u8(g->path, path_u8, sizeof(path_u8));
        sb_puts(&sb, "    { \"id\": \"");   sb_puts_json(&sb, g->id);
        sb_puts(&sb, "\", \"name\": \"");  sb_puts_json(&sb, g->name);
        sb_puts(&sb, "\", \"path\": \"");  sb_puts_json(&sb, path_u8);
        sb_puts(&sb, "\", \"exe\": \"");   sb_puts_json(&sb, g->exe);
        sb_printf(&sb, "\", \"steam_id\": %u", g->steam_id);
        sb_printf(&sb, ", \"auto\": %s }%s\n", g->auto_sync ? "true" : "false",
                  (i + 1 < c->game_count) ? "," : "");
    }
    sb_puts(&sb, "  ]\n}\n");

    ss_data_dir(dir, SS_PATH_MAX);
    ss_ensure_dir(dir);
    ss_path_join(dir, L"config.json", path, SS_PATH_MAX);

    {
        wchar_t temp[SS_PATH_MAX];
        ss_path_join(dir, L"config.json.new", temp, SS_PATH_MAX);
        ok = sb.ok && write_all_u8(temp, sb.buf, (int)sb.len);
        if (ok) ok = MoveFileExW(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
        if (!ok) ss_delete_file(temp);
    }
    sb_free(&sb);
    if (ok) api_publish_config(c);
    return ok;
}

int cfg_find_game(Config* c, const char* id) {
    int i;
    for (i = 0; i < c->game_count; i++)
        if (strcmp(c->games[i].id, id) == 0) return i;
    return -1;
}

/* -------------------------------------------------------------- cloud state */

/* Everything below goes through the transport layer, so "folder" and "rclone"
 * behave identically from here on. */
static char* remote_read_text(const Config* c, const char* name) {
    wchar_t tmp[SS_PATH_MAX];
    char* text;
    int rc;

    ss_temp_file(L"read.tmp.json", tmp, SS_PATH_MAX);
    ss_delete_file(tmp);

    rc = transport_read(c, name, tmp);
    if (rc <= 0) { ss_delete_file(tmp); return NULL; }

    text = read_all_u8(tmp, NULL);
    ss_delete_file(tmp);
    return text;
}

static int remote_write_text(const Config* c, const char* name, const char* data, int len) {
    wchar_t tmp[SS_PATH_MAX];
    int rc;

    ss_temp_file(L"write.tmp.json", tmp, SS_PATH_MAX);
    if (!write_all_u8(tmp, data, len)) return 0;
    rc = transport_write(c, name, tmp);
    ss_delete_file(tmp);
    return rc == 1;
}

int state_read_meta(const Config* c, const char* game_id, GameMeta* out) {
    char name[128];
    int found = 0;

    memset(out, 0, sizeof(*out));
    _snprintf_s(name, sizeof(name), _TRUNCATE, "game-%s-metadata.json", game_id);

    {
        char* text = remote_read_text(c, name);
        if (text) {
            Json j;
            if (json_parse(&j, text, (int)strlen(text)) > 0) {
                meta_from_json_entry(&j, json_root(&j), out);
                found = out->id[0] != 0;
                json_free(&j);
            }
            free(text);
        }
    }
    if (found) return 1;

    /* fall back to the central list */
    {
        char* text = remote_read_text(c, "game-list.json");
        if (text) {
            Json j;
            if (json_parse(&j, text, (int)strlen(text)) > 0) {
                int games = json_get(&j, json_root(&j), "games");
                int n = json_len(&j, games), i;
                for (i = 0; i < n; i++) {
                    int gt = json_at(&j, games, i);
                    GameMeta tmp;
                    meta_from_json_entry(&j, gt, &tmp);
                    if (strcmp(tmp.id, game_id) == 0) { *out = tmp; found = 1; break; }
                }
                json_free(&j);
            }
            free(text);
        }
    }
    return found;
}

int state_write_meta(const Config* c, const GameMeta* meta) {
    SB sb;
    char name[128];
    int ok;
    const Game* g = NULL;
    int gi = -1;
    {
        /* look up the local path so "sl" is filled in */
        int i;
        for (i = 0; i < c->game_count; i++)
            if (strcmp(c->games[i].id, meta->id) == 0) { gi = i; break; }
        if (gi >= 0) g = &c->games[gi];
    }

    sb_init(&sb);
    sb_put_meta_object(&sb, meta, g, c->device_id);

    _snprintf_s(name, sizeof(name), _TRUNCATE, "game-%s-metadata.json", meta->id);
    ok = sb.ok && remote_write_text(c, name, sb.buf, (int)sb.len);
    sb_free(&sb);
    return ok;
}

int state_upsert_game_list(const Config* c, const GameMeta* meta) {
    GameMeta* items = NULL;
    int count = 0, cap = 0, i, replaced = 0, ok;
    SB sb;
    char* text;

    text = remote_read_text(c, "game-list.json");

    if (text) {
        Json j;
        if (json_parse(&j, text, (int)strlen(text)) > 0) {
            int games = json_get(&j, json_root(&j), "games");
            int n = json_len(&j, games);

            if (n > 0) { items = (GameMeta*)calloc((size_t)n, sizeof(GameMeta)); cap = n; }
            for (i = 0; i < n && items; i++) {
                meta_from_json_entry(&j, json_at(&j, games, i), &items[i]);
                count++;
            }
            json_free(&j);
        }
        free(text);
    }

    for (i = 0; i < count; i++) {
        if (strcmp(items[i].id, meta->id) == 0) { items[i] = *meta; replaced = 1; break; }
    }
    if (!replaced) {
        if (count >= cap) {
            GameMeta* nb = (GameMeta*)realloc(items, (size_t)(count + 1) * sizeof(GameMeta));
            if (!nb) { free(items); return 0; }
            items = nb;
            cap = count + 1;
        }
        items[count++] = *meta;
    }

    sb_init(&sb);
    sb_puts(&sb, "{\"games\":[");
    for (i = 0; i < count; i++) {
        const GameMeta* m = &items[i];
        const Game* g = NULL;
        int gi = -1, k;
        for (k = 0; k < c->game_count; k++)
            if (strcmp(c->games[k].id, m->id) == 0) { gi = k; break; }
        if (gi >= 0) g = &c->games[gi];

        if (i) sb_putc(&sb, ',');
        if (g || !m->have_raw) sb_put_meta_object(&sb, m, g, c->device_id);
        else sb_puts(&sb, m->raw); /* foreign entry: keep byte-for-byte */
    }
    sb_puts(&sb, "]}");

    ok = sb.ok && remote_write_text(c, "game-list.json", sb.buf, (int)sb.len);
    sb_free(&sb);
    free(items);
    return ok;
}

/* -------------------------------------------------------------------- scan */

static void scan_walk(const wchar_t* dir, ScanResult* r) {
    wchar_t pattern[SS_PATH_MAX];
    WIN32_FIND_DATAW fd;
    HANDLE h;

    ss_path_join(dir, L"*", pattern, SS_PATH_MAX);
    h = FindFirstFileW(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;

    do {
        wchar_t full[SS_PATH_MAX];
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        ss_path_join(dir, fd.cFileName, full, SS_PATH_MAX);

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
            scan_walk(full, r);
        } else {
            FILETIME ft;
            ft.dwLowDateTime = fd.ftLastWriteTime.dwLowDateTime;
            ft.dwHighDateTime = fd.ftLastWriteTime.dwHighDateTime;

            r->file_count++;
            r->bytes += ((long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            if (!r->has_latest_write || ft_cmp(&ft, &r->latest_write) > 0) {
                r->latest_write = ft;
                r->has_latest_write = 1;
            }
        }
    } while (FindNextFileW(h, &fd));

    FindClose(h);
}

void scan_dir(const wchar_t* path, ScanResult* out) {
    memset(out, 0, sizeof(*out));
    if (!path || !path[0]) return;
    out->dir_exists = ss_dir_exists(path);
    if (out->dir_exists) scan_walk(path, out);
}

/* ------------------------------------------------------------------ decide */

const char* sync_status_name(SyncStatus s) {
    switch (s) {
        case SYNC_NEEDS_DOWNLOAD: return "needs download";
        case SYNC_NEEDS_UPLOAD:   return "needs upload";
        case SYNC_IN_SYNC:        return "in sync";
        case SYNC_UNSET_DIR:      return "no directory set";
        case SYNC_CONFLICT:       return "conflict";
        default:                  return "unknown";
    }
}

SyncStatus sync_decide(const ScanResult* scan, const Game* g, const GameMeta* meta) {
    if (!g || !g->path[0]) return SYNC_UNSET_DIR;

    /* never synced: nothing in the cloud yet */
    if (!meta || !meta->has_last_sync) {
        return scan->dir_exists ? SYNC_NEEDS_UPLOAD : SYNC_UNKNOWN;
    }
    if (!scan->dir_exists && !scan->has_latest_write) return SYNC_NEEDS_DOWNLOAD;
    if (!scan->has_latest_write) return SYNC_IN_SYNC; /* empty local dir */

    if (!meta->has_last_write) return SYNC_NEEDS_UPLOAD;

    switch (ft_cmp(&scan->latest_write, &meta->last_write)) {
        case 1:  return SYNC_NEEDS_UPLOAD;
        case -1: return SYNC_NEEDS_DOWNLOAD;
        default: return SYNC_IN_SYNC;
    }
}


SyncStatus sync_game_status(const Config* c,const Game* g,const ScanResult* scan,const GameMeta* meta) {
    SyncStatus st=sync_decide(scan,g,meta);V2Head head;int base=0,rc;char hash[65]={0};
    if(recovery_pending(g->id))return SYNC_CONFLICT;
    rc=v2_head_read(c,g->id,&head);if(rc<0)return SYNC_UNKNOWN;
    if(head.exists&&scan->dir_exists){
        if(v2_state_read(g->id,&base,hash,sizeof(hash))&&hash[0]){V2Manifest man;if(!v2_scan(g->path,&man))return SYNC_UNKNOWN;
            if(strcmp(man.digest,hash))st=head.revision!=base?SYNC_CONFLICT:SYNC_NEEDS_UPLOAD;
            else st=head.revision!=base?SYNC_NEEDS_DOWNLOAD:SYNC_IN_SYNC;v2_free(&man);
        }else st=scan->file_count>0?SYNC_CONFLICT:SYNC_NEEDS_DOWNLOAD;
    }
    return st;
}

/* -------------------------------------------------------------- local paths */

static void data_file(const wchar_t* name, wchar_t* out, int cch) {
    wchar_t dir[SS_PATH_MAX];
    ss_data_dir(dir, SS_PATH_MAX);
    ss_path_join(dir, name, out, cch);
}

/* ------------------------------------------------------------------- sync */

/* History retention is configured in preferences.json. */

static void stamp_now(char* out, int cb) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    _snprintf_s(out, (size_t)cb, _TRUNCATE, "%04d%02d%02d-%02d%02d%02d",
                st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
}

/* where a losing local version is parked when both sides changed */
static void conflict_file(const char* game_id, wchar_t* out, int cch) {
    wchar_t dir[SS_PATH_MAX];
    wchar_t name[200];
    char stamp[24];static volatile LONG serial=0;LONG sequence=InterlockedIncrement(&serial);

    {
        wchar_t base[SS_PATH_MAX];
        ss_data_dir(base, SS_PATH_MAX);
        ss_path_join(base, L"conflicts", dir, SS_PATH_MAX);
    }
    ss_ensure_dir(dir);

    stamp_now(stamp, sizeof(stamp));
    _snwprintf_s(name, sizeof(name) / sizeof(wchar_t), _TRUNCATE, L"%hs-%hs-%lu-%ld.zip", game_id, stamp,GetCurrentProcessId(),sequence);
    ss_path_join(dir, name, out, cch);
}

static int do_upload(const Config* c, const Game* g, const ScanResult* scan, GameMeta* meta,int resolve,int expected) {
    wchar_t tmp[SS_PATH_MAX], parked[MAX_PATH * 2];
    char zip_name[128], v2_zip[300], hist_name[400];
    char stamp[24];
    V2Manifest man;
    V2Head head;
    V2HistEntry entry;
    int base_rev = 0, rev;
    char base_hash[65] = { 0 };

    data_file(L"upload.tmp.zip", tmp, SS_PATH_MAX);
    LOGI("upload: compressing %ls (%d files, %lld bytes)", g->path, scan->file_count, scan->bytes);

    progress_stage("compressing");
    if (!zip_create_dir(g->path, tmp)) {
        LOGE("upload: compression failed for %s", g->id);
        ss_delete_file(tmp);
        return 0;
    }

    if (!v2_scan(g->path, &man)) {
        LOGE("upload: cannot hash complete save for %s", g->id);
        ss_delete_file(tmp);
        return 0;
    }
    v2_state_read(g->id, &base_rev, base_hash, sizeof(base_hash));
    if (v2_head_read(c, g->id, &head) < 0) {
        LOGE("upload: refusing to replace unreadable remote head for %s", g->id);
        ss_delete_file(tmp); v2_free(&man); return 0;
    }

    /* someone else published a revision we had not seen, and we changed files too */
    if ((resolve&&(expected<0||(expected==0&&head.exists)||(expected>0&&(!head.exists||head.revision!=expected)))) || (!resolve&&head.exists&&(!base_hash[0]||(head.revision!=base_rev&&strcmp(man.digest,base_hash))))) {
        wchar_t msg[400];
        conflict_file(g->id, parked, MAX_PATH * 2);
        if (CopyFileW(tmp,parked,TRUE)) {
            LOGE("v2: CONFLICT on %s (cloud rev %d, local base %d) - local copy at %ls",
                 g->id, head.revision, base_rev, parked);
            _snwprintf_s(msg, 400, _TRUNCATE,
                         L"Conflito em %hs: sua versao local foi guardada em conflicts.", g->id);
            app_notify(L"SaveSync", msg, 1);
            events_append("conflict", g->id, g->name, man.bytes);
        }
        ss_delete_file(tmp);v2_free(&man);return -2;
    }

    rev = head.exists ? head.revision : 0;
    if (rev < base_rev) rev = base_rev;
    rev += 1;

    /* archive the revision we are about to replace, before overwriting it */
    if (head.exists && head.revision > 0) {
        memset(&entry, 0, sizeof(entry));
        entry.revision = head.revision;
        entry.parent = head.parent;
        entry.bytes = head.bytes;
        _snprintf_s(entry.device, sizeof(entry.device), _TRUNCATE, "%s",
                    head.device[0] ? head.device : "?");
        stamp_now(stamp, sizeof(stamp));
        _snprintf_s(entry.stamp, sizeof(entry.stamp), _TRUNCATE, "%s", stamp);

        v2_history_name(g->id, &entry, hist_name, sizeof(hist_name));
        _snprintf_s(v2_zip, sizeof(v2_zip), _TRUNCATE, "v2/%s/save.zip", g->id);
        if (!transport_copy_remote(c, v2_zip, hist_name) || !v2_index_add(c, g->id, &entry)) {
            LOGE("v2: refusing to replace unarchived revision %d", head.revision);
            ss_delete_file(tmp); v2_free(&man); return 0;
        }
    }

    /* Recheck after archiving: a changed remote must not be overwritten. */
    {V2Head latest;int rc=v2_head_read(c,g->id,&latest);if(rc<0||latest.exists!=head.exists||(head.exists&&(latest.revision!=head.revision||strcmp(latest.device,head.device)||strcmp(latest.written_at,head.written_at)))){ss_delete_file(tmp);v2_free(&man);return rc<0?0:-2;}}

    /* v2 payload */
    _snprintf_s(v2_zip, sizeof(v2_zip), _TRUNCATE, "v2/%s/save.zip", g->id);
    progress_stage("uploading");
    if (transport_write(c, v2_zip, tmp) != 1) {
        LOGE("upload: v2 transfer failed for %s", g->id);
        ss_delete_file(tmp);
        v2_free(&man);
        return 0;
    }

    memset(&head, 0, sizeof(head));
    head.exists = 1;
    head.revision = rev;
    head.parent = resolve?expected:base_rev;
    head.files = man.count;
    head.bytes = man.bytes;
    _snprintf_s(head.device, sizeof(head.device), _TRUNCATE, "%s", c->device_id);
    {
        FILETIME now_ft;
        ft_now(&now_ft);
        ft_to_iso8601(&now_ft, head.written_at, sizeof(head.written_at));
    }

    progress_stage("publishing");
    if (!v2_manifest_write(c, g->id, &man, rev) || !v2_head_write(c, g->id, &head)) {
        LOGE("v2: publication failed; local revision was not advanced");
        ss_delete_file(tmp); v2_free(&man); return 0;
    }
    v2_prune(c, g->id, preferences_get().history_keep);
    v2_state_write(g->id, rev, man.digest);
    LOGI("v2: %s -> revision %d (%d files, %lld bytes, digest %.12s)",
         g->id, rev, man.count, man.bytes, man.digest);
    v2_free(&man);

    /* v1 mirror, so EmuSync and older builds keep working */
    _snprintf_s(zip_name, sizeof(zip_name), _TRUNCATE, "game-%s.zip", g->id);
    if (transport_mirror(c,v2_zip,zip_name,tmp) != 1)
        LOGW("upload: v1 mirror failed for %s", zip_name);
    ss_delete_file(tmp);

    ft_now(&meta->last_sync);
    meta->has_last_sync = 1;
    meta->last_write = scan->latest_write;
    meta->has_last_write = 1;
    meta->storage_bytes = scan->bytes;
    _snprintf_s(meta->last_synced_from, sizeof(meta->last_synced_from), _TRUNCATE, "%s", c->device_id);

    if (!state_write_meta(c, meta)) return 0;
    if (!state_upsert_game_list(c, meta)) return 0;

    events_append("upload", g->id, g->name, scan->bytes);
#ifndef SS_CONSOLE
    if(rev==1)media_sound("new-save");
#endif
    LOGI("upload: done for %s (%s)", g->id, zip_name);
    return 1;
}

static int do_download(const Config* c, const Game* g, GameMeta* meta,int expected) {
    progress_stage("downloading");
    wchar_t tmp[SS_PATH_MAX];
    char zip_name[128], v2_zip[300];
    char base_hash[65] = { 0 };
    int base_rev = 0, rc;
    V2Head head;

    data_file(L"download.tmp.zip", tmp, SS_PATH_MAX);
    ss_delete_file(tmp);

    v2_state_read(g->id, &base_rev, base_hash, sizeof(base_hash));
    if (v2_head_read(c, g->id, &head) < 0) return 0;

    if(expected>=0&&(!head.exists||head.revision!=expected))return -2;
    if (head.exists) {
        /* keep local work that was never pushed before replacing the folder */
        if (ss_dir_exists(g->path)) {
            V2Manifest man;
            if (v2_scan(g->path, &man)) {
                if ((!base_hash[0]&&man.count>0) || (base_hash[0]&&strcmp(man.digest,base_hash)!=0)) {
                    wchar_t parked[MAX_PATH * 2], msg[400];
                    conflict_file(g->id, parked, MAX_PATH * 2);
                    if (zip_create_dir(g->path, parked)) {
                        LOGE("v2: %s had local changes - parked at %ls before pulling rev %d",
                             g->id, parked, head.revision);
                        _snwprintf_s(msg, 400, _TRUNCATE,
                                     L"%hs tinha alteracoes locais; copia guardada em conflicts.", g->id);
                        app_notify(L"SaveSync", msg, 1);
                    }else{v2_free(&man);return 0;}
                }
                v2_free(&man);
            }else return 0;
        }

        _snprintf_s(v2_zip, sizeof(v2_zip), _TRUNCATE, "v2/%s/save.zip", g->id);
        rc = transport_read(c, v2_zip, tmp);
        if (rc == 1) {
            char digest[65];
            LOGI("download: v2 revision %d -> %ls", head.revision, g->path);
            if (!zip_replace_dir(tmp, g->path, meta->has_last_write ? &meta->last_write : NULL)) {
                LOGE("download: extraction failed for %s", g->id);
                ss_delete_file(tmp);
                return 0;
            }
            if (v2_manifest_digest(c, g->id, digest, sizeof(digest)))
                v2_state_write(g->id, head.revision, digest);
            ss_delete_file(tmp);
            events_append("download", g->id, g->name, meta->storage_bytes);
            LOGI("download: done for %s (rev %d)", g->id, head.revision);
            return 1;
        }
        if(rc<0){ss_delete_file(tmp);return 0;}
        LOGE("download: published v2 payload missing for %s; refusing a stale mirror",g->id);return 0;
    }

    _snprintf_s(zip_name, sizeof(zip_name), _TRUNCATE, "game-%s.zip", g->id);
    rc = transport_read(c, zip_name, tmp);
    if (rc == 0) {
        LOGW("download: no remote zip for %s", g->id);
        return 0;
    }
    if (rc < 0) {
        LOGE("download: transfer of %s failed", zip_name);
        return 0;
    }

    LOGI("download: extracting into %ls", g->path);
    if (!zip_replace_dir(tmp, g->path, meta->has_last_write ? &meta->last_write : NULL)) {
        LOGE("download: extraction failed for %s", g->id);
        ss_delete_file(tmp);
        return 0;
    }
    ss_delete_file(tmp);
    events_append("download", g->id, g->name, meta->storage_bytes);
    LOGI("download: done for %s", g->id);
    return 1;
}

/* One game in one direction.
 * Returns SYNC_ONE_UPLOADED / DOWNLOADED / IN_SYNC / FAILED / SKIPPED. */
static int sync_one_impl(Config* c, int index, int force_mode,int expected) {
    Game* g;
    ScanResult scan;
    GameMeta meta;
    SyncStatus st;
    int ok = -1;

    if (index < 0 || index >= c->game_count) return SYNC_ONE_FAILED;
    g = &c->games[index];
    if(recovery_pending(g->id)&&force_mode!=3&&force_mode!=4)return SYNC_ONE_CONFLICT;
    if (!transport_prepare(c)) return SYNC_ONE_FAILED;

    scan_dir(g->path, &scan);
    if (!state_read_meta(c, g->id, &meta)) {
        /* first time we see this game: seed the record from local config */
        memset(&meta, 0, sizeof(meta));
        _snprintf_s(meta.id, sizeof(meta.id), _TRUNCATE, "%s", g->id);
        _snprintf_s(meta.name, sizeof(meta.name), _TRUNCATE, "%s", g->name);
        meta.auto_sync = g->auto_sync;
    }

    st = sync_game_status(c, g, &scan, &meta);

    if(st==SYNC_CONFLICT&&force_mode!=3&&force_mode!=4)return SYNC_ONE_CONFLICT;
    if (force_mode == 1||force_mode==3) st = SYNC_NEEDS_UPLOAD;
    else if (force_mode == 2||force_mode==4) st = SYNC_NEEDS_DOWNLOAD;
    if (!g->path[0] || (!scan.dir_exists && st != SYNC_NEEDS_DOWNLOAD)) {
        LOGW("sync: %s -> %s (path %ls missing)", g->id, sync_status_name(st), g->path);
        return SYNC_ONE_SKIPPED;
    }

    if (force_mode == 1) st = SYNC_NEEDS_UPLOAD;
    else if (force_mode == 2) st = SYNC_NEEDS_DOWNLOAD;

    switch (st) {
        case SYNC_NEEDS_UPLOAD:   ok = do_upload(c, g, &scan, &meta,force_mode==3,expected); break;
        case SYNC_NEEDS_DOWNLOAD: ok = do_download(c, g, &meta,force_mode==4?expected:-1); break;
        case SYNC_IN_SYNC:
            if(!transport_repair_mirror(c,g->id))return SYNC_ONE_FAILED;
            LOGI("sync: %s -> in sync", g->id);
            return SYNC_ONE_IN_SYNC;
        default:
            LOGW("sync: %s -> %s", g->id, sync_status_name(st));
            return SYNC_ONE_SKIPPED;
    }

    if(ok==-2)return SYNC_ONE_CONFLICT;
    if (ok == 1) return (st == SYNC_NEEDS_UPLOAD) ? SYNC_ONE_UPLOADED : SYNC_ONE_DOWNLOADED;
    return SYNC_ONE_FAILED;
}

SyncReport sync_run(Config* c, int force_mode) {
    SyncReport rep;
    int i;

    memset(&rep, 0, sizeof(rep));

    if (c->transport == 0 && !c->remote[0]) { LOGE("sync: no remote path configured"); rep.total = rep.failed = c->game_count ? c->game_count : 1; return rep; }
    if (c->transport == 1 && !c->rclone_remote[0]) { LOGE("sync: no rclone remote configured"); rep.total = rep.failed = c->game_count ? c->game_count : 1; return rep; }

    for(i=0;i<c->game_count;i++)if(!recovery_pending(c->games[i].id))break;
    if(c->game_count&&i==c->game_count){rep.total=rep.failed=c->game_count;return rep;}
    if (!transport_prepare(c)) {
        LOGE("sync: could not prepare the remote destination");
        rep.total = rep.failed = c->game_count ? c->game_count : 1;
        return rep;
    }

    for (i = 0; i < c->game_count; i++) {
        rep.total++;
        switch (sync_one(c, i, force_mode)) {
            case SYNC_ONE_UPLOADED:   rep.uploaded++; break;
            case SYNC_ONE_DOWNLOADED: rep.downloaded++; break;
            case SYNC_ONE_IN_SYNC:    rep.in_sync++; break;
            case SYNC_ONE_SKIPPED:    rep.no_dir++; break;
            default:                  rep.failed++; break;
        }
    }

    LOGI("sync pass: %d games, %d up, %d down, %d in sync, %d failed, %d no-dir",
         rep.total, rep.uploaded, rep.downloaded, rep.in_sync, rep.failed, rep.no_dir);
    return rep;
}




/* Background pass: only games the user opted into (auto = true). */
SyncReport sync_run_auto(Config* c) {
    SyncReport rep;
    int i;

    memset(&rep, 0, sizeof(rep));
    if(preferences_paused())return rep;
    for(i=0;i<c->game_count;i++)if(c->games[i].auto_sync&&!guard_is_running(i)&&!recovery_pending(c->games[i].id))break;
    if(i==c->game_count)return rep;
    if (c->transport == 0 && !c->remote[0]) return rep;
    if (c->transport == 1 && !c->rclone_remote[0]) return rep;
    if (!transport_prepare(c)) return rep;

    for (i = 0; i < c->game_count; i++) {
        if(preferences_paused())break;
        if (!c->games[i].auto_sync || guard_is_running(i)||recovery_pending(c->games[i].id)) continue;
        rep.total++;
        switch (sync_one(c, i, 0)) {
            case SYNC_ONE_UPLOADED:   rep.uploaded++; break;
            case SYNC_ONE_DOWNLOADED: rep.downloaded++; break;
            case SYNC_ONE_IN_SYNC:    rep.in_sync++; break;
            case SYNC_ONE_SKIPPED:    rep.no_dir++; break;
            default:                  rep.failed++; break;
        }
    }
    LOGI("auto pass: %d games, %d up, %d down, %d in sync, %d failed",
         rep.total, rep.uploaded, rep.downloaded, rep.in_sync, rep.failed);
    return rep;
}

static int sync_restore_impl(Config* c, int index, int revision) {
    wchar_t tmp[SS_PATH_MAX];
    int ok;V2Head current;
    if (index < 0 || index >= c->game_count || revision <= 0 || !c->games[index].path[0]) return 0;
    if (c->games[index].exe[0]&&proc_running(c->games[index].exe)) return 0;
    if (!transport_prepare(c)) return 0;
    if(v2_head_read(c,c->games[index].id,&current)<0||!current.exists)return 0;
    ss_temp_file(L"restore.tmp.zip", tmp, SS_PATH_MAX);
    ss_delete_file(tmp);
    ok = v2_history_fetch(c, c->games[index].id, revision, tmp) &&
         zip_replace_dir(tmp, c->games[index].path, NULL);
    ss_delete_file(tmp);
    if (!ok) return 0;
    if (sync_one_impl(c,index,3,current.revision) != SYNC_ONE_UPLOADED) {
        LOGE("restore: local revision restored but publication failed for %s", c->games[index].id);
        return 0;
    }
    events_append("restore", c->games[index].id, c->games[index].name, 0);
    return 1;
}

int sync_one(Config* c, int index, int force_mode) {
    HANDLE lock = ss_engine_acquire();
    int rc;
    if (!lock) return SYNC_ONE_FAILED;
    if(index>=0&&index<c->game_count)progress_begin(c->games[index].id,c->games[index].name,"sync");
    rc = sync_one_impl(c, index, force_mode,-1);
    progress_end(rc);
    ss_engine_release(lock);
    return rc;
}
int sync_restore(Config* c, int index, int revision) {
    HANDLE lock = ss_engine_acquire();
    int rc;
    if (!lock) return 0;
    if(index>=0&&index<c->game_count)progress_begin(c->games[index].id,c->games[index].name,"restore");
    progress_stage("restoring");
    rc = sync_restore_impl(c, index, revision);
    if(rc)recovery_release(c->games[index].id);
    progress_end(rc?1:0);
    ss_engine_release(lock);
    return rc;
}

int sync_resolve(Config* c,int index,int use_local,int expected_revision){HANDLE lock=ss_engine_acquire();int rc;if(!lock||expected_revision<=0||index<0||index>=c->game_count||(recovery_pending(c->games[index].id)&&c->games[index].exe[0]&&proc_running(c->games[index].exe))){if(lock)ss_engine_release(lock);return SYNC_ONE_CONFLICT;}if(index>=0&&index<c->game_count)progress_begin(c->games[index].id,c->games[index].name,"resolve");rc=sync_one_impl(c,index,use_local?3:4,expected_revision);if(rc==SYNC_ONE_UPLOADED||rc==SYNC_ONE_DOWNLOADED)recovery_release(c->games[index].id);progress_end(rc);ss_engine_release(lock);return rc;}

/* The preview owns an immutable cached ZIP. Recheck the destination immediately
 * before replacement and let the existing publisher recheck the remote head. */
int sync_restore_archive(Config* c,int index,const wchar_t* archive,int expected_revision,const char* local_digest,int local_exists){HANDLE lock=ss_engine_acquire();V2Head head;V2Manifest local;int ok=0,exists;memset(&local,0,sizeof(local));if(!lock)return 0;
if(index<0||index>=c->game_count||expected_revision<=0)goto done;
progress_begin(c->games[index].id,c->games[index].name,"restore");progress_stage("restoring");
if(c->games[index].exe[0]&&proc_running(c->games[index].exe))goto done;
if(v2_head_read(c,c->games[index].id,&head)!=1||head.revision!=expected_revision)goto done;
exists=ss_dir_exists(c->games[index].path);if(exists!=local_exists)goto done;if(exists&&(!v2_scan(c->games[index].path,&local)||strcmp(local.digest,local_digest)))goto done;
if(c->games[index].exe[0]&&proc_running(c->games[index].exe))goto done;
if(!zip_replace_dir(archive,c->games[index].path,NULL))goto done;
ok=-1;if(sync_one_impl(c,index,3,expected_revision)==SYNC_ONE_UPLOADED){ok=1;events_append("restore",c->games[index].id,c->games[index].name,0);}else LOGE("restore: preview applied locally but publication failed; previous folder preserved");
done:v2_free(&local);progress_end(ok==1?1:0);ss_engine_release(lock);return ok;}

int sync_restore_local(Config* c,int index,const wchar_t* archive,const char* digest,int existed){HANDLE lock=ss_engine_acquire();V2Manifest local;int exists,ok=0;memset(&local,0,sizeof(local));if(!lock)return 0;if(index<0||index>=c->game_count)goto done;progress_begin(c->games[index].id,c->games[index].name,"restore");progress_stage("restoring");if(c->games[index].exe[0]&&proc_running(c->games[index].exe))goto done;exists=ss_dir_exists(c->games[index].path);if(exists!=existed)goto done;if(exists&&(!v2_scan(c->games[index].path,&local)||strcmp(local.digest,digest)))goto done;if(!recovery_hold(c->games[index].id))goto done;if(c->games[index].exe[0]&&proc_running(c->games[index].exe))goto done;ok=zip_replace_dir(archive,c->games[index].path,NULL);if(ok)events_append("restore-local",c->games[index].id,c->games[index].name,0);done:v2_free(&local);progress_end(ok?1:0);ss_engine_release(lock);return ok;}
int sync_publish_recovery(Config* c,int index,int expected){HANDLE lock=ss_engine_acquire();int rc=SYNC_ONE_CONFLICT;if(!lock)return SYNC_ONE_FAILED;if(index>=0&&index<c->game_count&&expected>=0&&recovery_pending(c->games[index].id)&&!(c->games[index].exe[0]&&proc_running(c->games[index].exe))){progress_begin(c->games[index].id,c->games[index].name,"resolve");rc=sync_one_impl(c,index,3,expected);if(rc==SYNC_ONE_UPLOADED)recovery_release(c->games[index].id);progress_end(rc);}ss_engine_release(lock);return rc;}
