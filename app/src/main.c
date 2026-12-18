/* SaveSync - lightweight EmuSync-compatible save agent (Win32, no runtime). */
#include "util.h"
#include "sync.h"
#include "app.h"
#include "manifest.h"
#include "ports.h"
#include "transport.h"
#include "gdrive.h"
#include "guard.h"
#include "process.h"
#include "v2.h"
#include "api.h"
#include "webui.h"
#include "zip.h"
#include "ui.h"
#include "tray_menu.h"
#include "preferences.h"
#include "media.h"
#include "json.h"

#include <shellapi.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "gdi32.lib")

#define SS_APP_NAME L"SaveSync"
#define SS_VERSION  L"0.1.2"

#define WM_TRAY_MSG  (WM_APP + 1)
#define IDM_SYNC     1001
#define IDM_OPEN_DIR 1002
#define IDM_OPEN_LOG 1003
#define IDM_STATUS   1004
#define IDM_EXIT     1005
#define IDM_WINDOW   1006
#define IDT_HEARTBEAT 1
#define IDT_TASKBAR   2
#define IDT_GUARD     3

static void tray_balloon(const wchar_t* title, const wchar_t* msg, DWORD flags);

static Config g_cfg;
static NOTIFYICONDATAW g_nid;
static HWND g_hwnd = NULL;
static ULONGLONG g_last_run = 0;
static wchar_t g_log_path[SS_PATH_MAX];

/* ------------------------------------------------------------------ app API */

Config* app_config(void) { return &g_cfg; }

HICON app_icon(void) {
    HICON h = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(1));
    return h ? h : LoadIconW(NULL, IDI_APPLICATION);
}

void app_manifest_path(wchar_t* out, int cch) {
    wchar_t exe[MAX_PATH];
    wchar_t* slash;
    DWORD n = GetModuleFileNameW(NULL, exe, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) { out[0] = 0; return; }
    slash = wcsrchr(exe, L'\\');
    if (slash) *slash = 0;
    ss_path_join(exe, L"manifest.bin", out, cch);
}

void app_webroot(wchar_t* out, int cch) {
    wchar_t exe[MAX_PATH];
    wchar_t* slash;
    DWORD n = GetModuleFileNameW(NULL, exe, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) { out[0] = 0; return; }
    slash = wcsrchr(exe, L'\\');
    if (slash) *slash = 0;
    ss_path_join(exe, L"webui", out, cch);
}

void app_slug(const char* name, char* out, int cb) {
    int i, o = 0, last_dash = 1;
    if (cb <= 1) return;
    for (i = 0; name[i] && o < cb - 1 && o < 63; i++) {
        char c = name[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            out[o++] = c;
            last_dash = 0;
        } else if (!last_dash) {
            out[o++] = '-';
            last_dash = 1;
        }
    }
    while (o > 0 && out[o - 1] == '-') o--;
    out[o] = 0;
    if (o == 0) { _snprintf_s(out, (size_t)cb, _TRUNCATE, "game"); }
}

void app_set_status(const wchar_t* text) { (void)text; }

void app_notify(const wchar_t* title, const wchar_t* msg, int warn) {
    if (!g_nid.hWnd) { LOGI("notify: %ls", msg); return; }
    tray_balloon(title, msg, warn ? NIIF_WARNING : NIIF_INFO);
}
static UINT g_taskbar_msg;

/* ------------------------------------------------------------------- tray */

static void tray_balloon(const wchar_t* title, const wchar_t* msg, DWORD flags) {
    Preferences p=preferences_get();
    if((flags==NIIF_WARNING||flags==NIIF_ERROR)?!p.notify_errors:!p.notify_success)return;
    NOTIFYICONDATAW nid = g_nid;
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = flags | NIIF_NOSOUND;
    media_sound((flags==NIIF_WARNING||flags==NIIF_ERROR)?"error":"toast");
    wcsncpy_s(nid.szInfoTitle, 64, title, _TRUNCATE);
    wcsncpy_s(nid.szInfo, 256, msg, _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

static void tray_init(HWND hwnd) {
    ZeroMemory(&g_nid, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = hwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAY_MSG;
    g_nid.hIcon = app_icon();
    wcscpy_s(g_nid.szTip, 128, L"SaveSync " SS_VERSION L" - starting");
    Shell_NotifyIconW(NIM_ADD, &g_nid);
    g_nid.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &g_nid);
}

static void tray_update_tip(void) {
    wchar_t tip[128];
    _snwprintf_s(tip, 128, _TRUNCATE, L"SaveSync - %d games - next sync in %ds",
                 g_cfg.game_count, g_cfg.interval_sec);
    wcsncpy_s(g_nid.szTip, 128, tip, _TRUNCATE);
    g_nid.uFlags = NIF_TIP;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

static void open_path(const wchar_t* path) {
    ShellExecuteW(NULL, L"open", path, NULL, NULL, SW_SHOWNORMAL);
}

static void show_status_box(void) {
    wchar_t root[SS_PATH_MAX];
    app_webroot(root, SS_PATH_MAX);
    webui_request_status();
    if (!webui_show(root)) ui_show();
}

static void run_sync_and_report(int automatic) {
    SyncReport rep = automatic ? sync_run_auto(&g_cfg) : sync_run(&g_cfg,0);
    wchar_t msg[256];

    _snwprintf_s(msg, 256, _TRUNCATE,
                 L"%d enviados, %d baixados, %d em dia%s",
                 rep.uploaded, rep.downloaded, rep.in_sync,
                 rep.failed ? L" (com falhas)" : L"");
    if (rep.uploaded || rep.downloaded || rep.failed)
        tray_balloon(L"SaveSync", msg, rep.failed ? NIIF_WARNING : NIIF_INFO);
    tray_update_tip();
}

/* --------------------------------------------------------------- window proc */

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_MEASUREITEM: if(tray_menu_measure((MEASUREITEMSTRUCT*)lp))return TRUE;break;
        case WM_DRAWITEM: if(tray_menu_draw((DRAWITEMSTRUCT*)lp))return TRUE;break;
        case WM_TRAY_MSG:
            if (LOWORD(lp) == WM_RBUTTONUP || LOWORD(lp) == WM_CONTEXTMENU) {
                UINT command=tray_menu_show(hwnd);
                if(command)PostMessageW(hwnd,WM_COMMAND,command,0);
            } else if (LOWORD(lp) == WM_LBUTTONDBLCLK) {
                wchar_t root[SS_PATH_MAX];
                app_webroot(root, SS_PATH_MAX);
                if (!webui_show(root)) ui_show();
            }
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wp)) {
                case IDM_WINDOW: {
                    wchar_t root[SS_PATH_MAX];
                    app_webroot(root, SS_PATH_MAX);
                    if (!webui_show(root)) ui_show();
                    break;
                }
                case IDM_SYNC:     run_sync_and_report(0); break;
                case IDM_STATUS:   show_status_box(); break;
                case IDM_OPEN_DIR: {
                    wchar_t dir[SS_PATH_MAX];
                    ss_data_dir(dir, SS_PATH_MAX);
                    open_path(dir);
                    break;
                }
                case IDM_OPEN_LOG: open_path(g_log_path); break;
                case IDM_EXIT:     DestroyWindow(hwnd); break;
            }
            return 0;

        case WM_TIMER:
            if (wp == IDT_HEARTBEAT) {
                ULONGLONG now = GetTickCount64();
                if (now - g_last_run >= (ULONGLONG)g_cfg.interval_sec * 1000ULL) {
                    g_last_run = now;
                    run_sync_and_report(1);
                }
            } else if (wp == IDT_GUARD) {
                guard_tick();
            } else if (wp == IDT_TASKBAR && g_taskbar_msg) {
                /* Explorer restarted: re-add the icon */
                tray_init(hwnd);
                KillTimer(hwnd, IDT_TASKBAR);
            }
            return 0;

        case WM_ENDSESSION:
        case WM_DESTROY:
            Shell_NotifyIconW(NIM_DELETE, &g_nid);
            PostQuitMessage(0);
            return 0;

        default:
            if (msg == g_taskbar_msg) {
                SetTimer(hwnd, IDT_TASKBAR, 2000, NULL);
                return 0;
            }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* -------------------------------------------------------------- console mode */

static void attach_console(void) {
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) AllocConsole();
    freopen("CONOUT$", "w", stdout);
    freopen("CONOUT$", "w", stderr);
}

static void print_status_full(void) {
    int i;
    wprintf(L"SaveSync 0.1.2   device=%hs\n", g_cfg.device_id);
    wprintf(L"remote=%ls\n", g_cfg.remote);
    for (i = 0; i < g_cfg.game_count; i++) {
        Game* g = &g_cfg.games[i];
        ScanResult scan;
        GameMeta meta;
        SyncStatus st;

        scan_dir(g->path, &scan);
        if (!state_read_meta(&g_cfg, g->id, &meta)) memset(&meta, 0, sizeof(meta));
        st = sync_game_status(&g_cfg, g, &scan, &meta);

        wprintf(L"  %-24hs [%-14hs] %d files, %lld bytes\n",
                g->id, sync_status_name(st), scan.file_count, scan.bytes);
        wprintf(L"      path=%ls\n", g->path);
        wprintf(L"      exe=%hs auto=%d jogando=%d\n", g->exe[0] ? g->exe : "(nenhum)", g->auto_sync, guard_is_running(i));
        if (!scan.dir_exists) wprintf(L"      (pasta nao existe)\n");
    }
}

static int cli_add(int argc, wchar_t** argv) {
    Game g;
    if (argc < 3) { printf("usage: --add <id> <name> <path>\n"); return 2; }
    memset(&g, 0, sizeof(g));
    w_to_u8(argv[0], g.id, sizeof(g.id));
    w_to_u8(argv[1], g.name, sizeof(g.name));
    wcscpy_s(g.path, SS_PATH_MAX, argv[2]);
    g.auto_sync = 1;

    if (cfg_find_game(&g_cfg, g.id) >= 0) {
        printf("game '%s' already configured\n", g.id);
        return 1;
    }
    if (g_cfg.game_count >= SS_MAX_GAMES) { printf("too many games\n"); return 1; }
    g_cfg.games[g_cfg.game_count++] = g;
    if (!cfg_save(&g_cfg)) { printf("failed to save config\n"); return 1; }
    printf("added %s\n", g.id);
    return 0;
}

static int known_by_name(const char* name) {
    int i;
    for (i = 0; i < g_cfg.game_count; i++) {
        if (_stricmp(g_cfg.games[i].name, name) == 0) return 1;
        if (_stricmp(g_cfg.games[i].id, name) == 0) return 1;
    }
    return 0;
}

/* Guaranteed pre-game pull: sync first, then start the game detached. */
/* --------------------------------------------------------------- api client */

static int cli_api_call(int argc, wchar_t** argv) {
    char arg[512];
    char token[128];
    char req[1024];
    static char reply[262144];
    HANDLE h;
    DWORD got = 0, wrote = 0, mode = PIPE_READMODE_MESSAGE;
    char* cmd;
    char* id;

    if (argc < 1) {
        printf("usage: --api-call <cmd>            ex: list, sync, detect\n"
               "       --api-call sync:<id>\n"
               "       --api-call history:<id>\n"
               "       --api-call restore:<id>:<rev>\n");
        return 2;
    }
    w_to_u8(argv[0], arg, sizeof(arg));
    cmd = arg;
    id = strchr(arg, ':');
    if (id) { *id++ = 0; }

    api_token(token, sizeof(token));

    if (strcmp(cmd, "restore") == 0) {
        char* rev = id ? strchr(id, ':') : NULL;
        if (rev) { *rev++ = 0; }
        _snprintf_s(req, sizeof(req), _TRUNCATE,
                    "{\"token\":\"%s\",\"cmd\":\"restore\",\"id\":\"%s\",\"rev\":\"%s\"}",
                    token, id ? id : "", rev ? rev : "0");
    } else if (id && id[0]) {
        _snprintf_s(req, sizeof(req), _TRUNCATE,
                    "{\"token\":\"%s\",\"cmd\":\"%s\",\"id\":\"%s\"}", token, cmd, id);
    } else {
        _snprintf_s(req, sizeof(req), _TRUNCATE, "{\"token\":\"%s\",\"cmd\":\"%s\"}", token, cmd);
    }

    h = CreateFileW(L"\\\\.\\pipe\\savesync", GENERIC_READ | GENERIC_WRITE, 0, NULL,
                    OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        printf("API nao esta rodando (abra savesync.exe ou use --api)\n");
        return 1;
    }
    SetNamedPipeHandleState(h, &mode, NULL, NULL);
    if (!WriteFile(h, req, (DWORD)strlen(req), &wrote, NULL)) { CloseHandle(h); return 1; }
    if (!ReadFile(h, reply, sizeof(reply) - 1, &got, NULL)) { CloseHandle(h); return 1; }
    reply[got] = 0;
    printf("%s\n", reply);
    CloseHandle(h);
    {
        Json j;
        int ok = 0;
        if (json_parse(&j, reply, (int)got) > 0) {
            ok = json_bool(&j, json_get(&j, json_root(&j), "ok"), 0);
            json_free(&j);
        }
        return ok ? 0 : 1;
    }
}

/* ---------------------------------------------------------------- api host */

static int cli_api_host(void) {
    /* headless agent: no tray, no window; just the pipe */
    HANDLE mutex = CreateMutexW(NULL, FALSE, L"SaveSync.Agent.SingleInstance");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        printf("ja existe um agente rodando\n");
        return 1;
    }
    api_start();
    printf("API ouvindo em \\\\.\\pipe\\savesync (Ctrl+C para sair)\n");
    for (;;) Sleep(1000);
    return 0;
}
static int cli_history(int argc, wchar_t** argv) {
    char id[64];
    V2HistEntry list[V2_MAX_HISTORY];
    int n, i;

    if (argc < 1) { printf("usage: --history <id>\n"); return 2; }
    w_to_u8(argv[0], id, sizeof(id));

    n = v2_index_read(&g_cfg, id, list, V2_MAX_HISTORY);
    if (n <= 0) { printf("sem historico para %s\n", id); return 1; }

    printf("historico de %s (%d revisoes):\n", id, n);
    for (i = 0; i < n; i++)
        printf("  rev %-4d %s  %-12s %10lld bytes\n",
               list[i].revision, list[i].stamp, list[i].device, list[i].bytes);
    return 0;
}

static int cli_restore(int argc, wchar_t** argv) {
    char id[64];
    int rev, idx;

    if (argc < 2) { printf("usage: --restore <id> <revisao>\n"); return 2; }
    w_to_u8(argv[0], id, sizeof(id));
    rev = _wtoi(argv[1]);

    idx = cfg_find_game(&g_cfg, id);
    if (idx < 0) { printf("game not found: %s\n", id); return 1; }

    if (!sync_restore(&g_cfg, idx, rev)) {
        printf("restore falhou; confira o log e as copias de recuperacao\n");
        return 1;
    }
    printf("revisao %d restaurada e publicada como nova revisao\n", rev);
    return 0;
}

static int cli_launch(int argc, wchar_t** argv) {    char id[64];
    int idx;
    wchar_t cmd[2048];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    int i, n;

    if (argc < 2) {
        printf("usage: --launch <id> \"<caminho do jogo.exe>\" [argumentos...]\n");
        return 2;
    }

    w_to_u8(argv[0], id, sizeof(id));
    idx = cfg_find_game(&g_cfg, id);

    if (idx >= 0) {
        int rc = sync_one(&g_cfg, idx, 0);
        LOGI("launch: pre-game sync for %s -> %d", id, rc);
        if (rc == SYNC_ONE_DOWNLOADED) printf("save atualizado da nuvem\n");
    } else {
        printf("aviso: %s nao esta no config; iniciando sem sincronizar\n", id);
    }

    /* keep the game's process name inside the config so the watchdog tracks it */
    if (idx >= 0 && !g_cfg.games[idx].exe[0]) {
        const wchar_t* base = wcsrchr(argv[1], L'\\');
        char exe_u8[96];
        w_to_u8(base ? base + 1 : argv[1], exe_u8, sizeof(exe_u8));
        _snprintf_s(g_cfg.games[idx].exe, sizeof(g_cfg.games[idx].exe), _TRUNCATE, "%s", exe_u8);
        cfg_save(&g_cfg);
    }

    cmd[0] = 0;
    n = _snwprintf_s(cmd, 2048, _TRUNCATE, L"\"%ls\"", argv[1]);
    for (i = 2; i < argc && n > 0 && n < 2000; i++)
        n += _snwprintf_s(cmd + n, (size_t)(2048 - n), _TRUNCATE, L" %ls", argv[i]);

    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));

    if (!CreateProcessW(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        printf("nao consegui iniciar o jogo (erro %lu)\n", GetLastError());
        return 1;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    printf("jogo iniciado: %ls\n", argv[1]);
    return 0;
}

/* Fills the Steam id of games configured before this field existed, so the UI
 * can show real artwork without asking the user to re-detect. */
static int enrich_steam_ids(void) {
    wchar_t mp[SS_PATH_MAX];
    int i, changed = 0;

    app_manifest_path(mp, SS_PATH_MAX);
    if (!ss_file_exists(mp)) return 0;

    for (i = 0; i < g_cfg.game_count; i++) {
        unsigned id;
        if (g_cfg.games[i].steam_id) continue;
        id = manifest_steam_id_by_name(mp, g_cfg.games[i].name);
        if (id) {
            g_cfg.games[i].steam_id = id;
            changed++;
        }
    }
    if (changed) {
        cfg_save(&g_cfg);
        LOGI("enrich: %d jogo(s) ganharam Steam app id", changed);
    }
    return changed;
}
static int cli_set_exe(int argc, wchar_t** argv) {    int idx;
    if (argc < 2) { printf("usage: --set-exe <id> <nome-do-processo.exe>\n"); return 2; }
    {
        char id[64];
        w_to_u8(argv[0], id, sizeof(id));
        idx = cfg_find_game(&g_cfg, id);
        if (idx < 0) { printf("game not found: %s\n", id); return 1; }
    }
    w_to_u8(argv[1], g_cfg.games[idx].exe, sizeof(g_cfg.games[idx].exe));
    g_cfg.games[idx].auto_sync = 1;
    if (!cfg_save(&g_cfg)) { printf("failed to save config\n"); return 1; }
    printf("exe for %s set to %s\n", g_cfg.games[idx].id, g_cfg.games[idx].exe);
    return 0;
}

static int cli_set_rclone(int argc, wchar_t** argv) {
    wchar_t msg[600];

    if (argc < 1) {
        printf("usage: --rclone <remote:path> [caminho do rclone.exe]\n"
               "   ex: --rclone \"gdrive:EmuSync_Data\"\n");
        return 2;
    }

    g_cfg.transport = 1;
    wcsncpy_s(g_cfg.rclone_remote, SS_PATH_MAX, argv[0], _TRUNCATE);
    if (argc >= 2) wcsncpy_s(g_cfg.rclone_path, SS_PATH_MAX, argv[1], _TRUNCATE);

    if (!cfg_save(&g_cfg)) { printf("failed to save config\n"); return 1; }

    if (transport_probe(&g_cfg, msg, 600)) {
        wprintf(L"%ls\n", msg);
        return 0;
    }
    wprintf(L"FALHA: %ls\n", msg);
    return 1;
}

static int cli_detect(int add) {
    wchar_t mpath[SS_PATH_MAX];
    Suggestion* s;
    int n, i, added = 0;

    app_manifest_path(mpath, SS_PATH_MAX);
    s=(Suggestion*)calloc(64,sizeof(Suggestion));if(!s)return 1;
    n=ports_detect(NULL,s,64,known_by_name);if(n<0)n=0;
    if(ss_file_exists(mpath)){int catalog=manifest_detect(mpath,s+n,64-n,known_by_name);if(catalog>0)n+=catalog;}
    printf("detected %d game(s) not yet configured:\n", n);
    for (i = 0; i < n; i++) {
        printf("  %-42s ", s[i].name);
        wprintf(L"%ls\n", s[i].path);

        if (add && g_cfg.game_count < SS_MAX_GAMES) {
            Game* g = &g_cfg.games[g_cfg.game_count];
            memset(g, 0, sizeof(*g));
            app_slug(s[i].name, g->id, sizeof(g->id));
            _snprintf_s(g->name, sizeof(g->name), _TRUNCATE, "%s", s[i].name);
            wcsncpy_s(g->path, SS_PATH_MAX, s[i].path, _TRUNCATE);
            _snprintf_s(g->exe, sizeof(g->exe), _TRUNCATE, "%s", s[i].exe);
            g->steam_id = s[i].steam_id;
            g->auto_sync = 1; /* background sync; the process hook is optional */
            g_cfg.game_count++;
            added++;
        }
    }
    free(s);

    if (add && added > 0) {
        guard_reset();
        cfg_save(&g_cfg);
        printf("added %d game(s) to config.json\n", added);
    }
    return 0;
}

static void make_default_config(void) {
    wchar_t name[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD n = MAX_COMPUTERNAME_LENGTH + 1;
    wchar_t dir[SS_PATH_MAX];
    if (!GetComputerNameW(name, &n)) wcscpy_s(name, 32, L"this-device");
    memset(&g_cfg, 0, sizeof(g_cfg));
    w_to_u8(name, g_cfg.device_id, sizeof(g_cfg.device_id));
    g_cfg.interval_sec = 120;

    /* default remote: %USERPROFILE%\EmuSync_Data (a plain folder works too) */
    {
        wchar_t profile[MAX_PATH];
        profile[0] = 0;
        GetEnvironmentVariableW(L"USERPROFILE", profile, MAX_PATH);
        ss_path_join(profile, L"EmuSync_Data", g_cfg.remote, SS_PATH_MAX);
    }

    ss_data_dir(dir, SS_PATH_MAX);
    ss_ensure_dir(dir);
    cfg_save(&g_cfg);
}

static int cli_detect_json(const wchar_t* root,int incomplete){SB request,reply;char token[128],folder[SS_PATH_MAX*4];Json json;int ok=0;api_token(token,sizeof(token));sb_init(&request);sb_init(&reply);sb_puts(&request,"{\"cmd\":\"detect\",\"includeExisting\":true,\"token\":\"");sb_puts_json(&request,token);sb_putc(&request,'"');if(incomplete)sb_puts(&request,",\"includeIncomplete\":true");if(root&&root[0]){w_to_u8(root,folder,sizeof(folder));sb_puts(&request,",\"root\":\"");sb_puts_json(&request,folder);sb_putc(&request,'"');}sb_putc(&request,'}');api_dispatch(request.buf,(int)request.len,&reply);if(reply.buf)puts(reply.buf);if(reply.buf&&json_parse(&json,reply.buf,(int)reply.len)>0){ok=json_bool(&json,json_get(&json,json_root(&json),"ok"),0);json_free(&json);}sb_free(&request);sb_free(&reply);return ok?0:1;}

static int cli_game_icon_json(const char* id){SB request,reply;char token[128];api_token(token,sizeof(token));sb_init(&request);sb_init(&reply);sb_puts(&request,"{\"cmd\":\"game-icon\",\"id\":\"");sb_puts_json(&request,id);sb_puts(&request,"\",\"token\":\"");sb_puts_json(&request,token);sb_puts(&request,"\"}");api_dispatch(request.buf,(int)request.len,&reply);if(reply.buf)puts(reply.buf);sb_free(&request);sb_free(&reply);return 0;}

/* --------------------------------------------------------------------- main */

static int app_main(int argc, wchar_t** argv) {
    preferences_load();
    int is_cli = 0, i;
    wchar_t dir[SS_PATH_MAX];

    for (i = 1; i < argc; i++) {
        if (wcscmp(argv[i], L"--window") == 0) continue;
        if (wcscmp(argv[i], L"--web") == 0) continue;
        if (wcsncmp(argv[i], L"--", 2) == 0) { is_cli = 1; break; }
    }

    ss_data_dir(dir, SS_PATH_MAX);
    ss_ensure_dir(dir);
    ss_path_join(dir, L"save-sync.log", g_log_path, SS_PATH_MAX);
    log_open(g_log_path);

    if(argc>1&&!wcsncmp(argv[1],L"--google-drive-",15)){int result=gdrive_cli(argc,argv);log_close();return result;}
    g_taskbar_msg = RegisterWindowMessageW(L"TaskbarCreated");

#ifndef SS_CONSOLE
    if (is_cli) attach_console();
#endif
    {
        int cfg_state = cfg_load(&g_cfg);
        if (cfg_state == 0) {
            LOGI("no config found, creating default");
            make_default_config();
            cfg_load(&g_cfg);
        } else if (cfg_state < 0) {
            LOGE("config.json is missing required fields - leaving the file untouched");
            if (is_cli) {
                printf("config.json is invalid. Fix it or delete it to start over.\n");
                log_close();
                return 2;
            }
            MessageBoxW(NULL, L"config.json invalido. Corrija o arquivo ou apague para recomecar.",
                        SS_APP_NAME, MB_OK | MB_ICONERROR);
            log_close();
            return 2;
        }
    }
    enrich_steam_ids();
    LOGI("SaveSync 0.1.2 starting (device=%s, games=%d)", g_cfg.device_id, g_cfg.game_count);

    if (is_cli) {
        int rc = 0;
        if (wcscmp(argv[1], L"--sync") == 0) {
            SyncReport rep = sync_run(&g_cfg, 0);
            printf("sync: %d up, %d down, %d in-sync, %d failed\n",
                   rep.uploaded, rep.downloaded, rep.in_sync, rep.failed);
            rc = rep.failed ? 1 : 0;
        } else if (wcscmp(argv[1], L"--sync-upload") == 0) {
            SyncReport rep = sync_run(&g_cfg, 1);
            printf("upload: %d ok, %d failed\n", rep.uploaded, rep.failed);
            rc = rep.failed ? 1 : 0;
        } else if (wcscmp(argv[1], L"--sync-download") == 0) {
            SyncReport rep = sync_run(&g_cfg, 2);
            printf("download: %d ok, %d failed\n", rep.downloaded, rep.failed);
            rc = rep.failed ? 1 : 0;
        } else if (wcscmp(argv[1], L"--status") == 0) {
            print_status_full();
        } else if(!wcscmp(argv[1],L"--resolve-conflict")) {char id[64];int index,revision=argc>4?_wtoi(argv[4]):0;int choice=argc>3&&!wcscmp(argv[3],L"local")?1:argc>3&&!wcscmp(argv[3],L"cloud")?0:-1;if(argc<5||choice<0||revision<=0)rc=2;else{w_to_u8(argv[2],id,sizeof(id));index=cfg_find_game(&g_cfg,id);int result=index<0?SYNC_ONE_FAILED:sync_resolve(&g_cfg,index,choice,revision);rc=result==SYNC_ONE_UPLOADED||result==SYNC_ONE_DOWNLOADED?0:1;printf("conflict resolution: %s\n",rc?"not applied; refresh the remote revision":"applied");}
        } else if (wcscmp(argv[1], L"--game-icon-json") == 0) {char id[64]={0};if(argc>2)w_to_u8(argv[2],id,sizeof(id));rc=cli_game_icon_json(id);
        } else if (wcscmp(argv[1], L"--detect-json") == 0) {
            rc=cli_detect_json(argc>2?argv[2]:NULL,argc>3&&!wcscmp(argv[3],L"--include-incomplete"));
        } else if (wcscmp(argv[1], L"--detect") == 0) {
            rc = cli_detect(argc > 2 && wcscmp(argv[2], L"--add") == 0);
        } else if (wcscmp(argv[1], L"--api-call") == 0) {
            rc = cli_api_call(argc - 2, argv + 2);
        } else if (wcscmp(argv[1], L"--api") == 0) {
            rc = cli_api_host();
        } else if (wcscmp(argv[1], L"--history") == 0) {
            rc = cli_history(argc - 2, argv + 2);
        } else if (wcscmp(argv[1], L"--restore") == 0) {
            rc = cli_restore(argc - 2, argv + 2);
        } else if (wcscmp(argv[1], L"--launch") == 0) {
            rc = cli_launch(argc - 2, argv + 2);
        } else if (wcscmp(argv[1], L"--set-exe") == 0) {
            rc = cli_set_exe(argc - 2, argv + 2);
        } else if (wcscmp(argv[1], L"--rclone") == 0) {
            rc = cli_set_rclone(argc - 2, argv + 2);
        } else if (wcscmp(argv[1], L"--rclone-test") == 0) {
            wchar_t msg[600];
            int ok = transport_probe(&g_cfg, msg, 600);
            wprintf(L"%ls\n", msg);
            rc = ok ? 0 : 1;
        } else if (wcscmp(argv[1], L"--add") == 0) {
            rc = cli_add(argc - 2, argv + 2);
        } else if (wcscmp(argv[1], L"--init") == 0) {
            make_default_config();
            printf("config written to %%LOCALAPPDATA%%\\SaveSync\\config.json\n");
        } else {
            printf("SaveSync 0.1.2\n"
                   "  --sync | --sync-upload | --sync-download\n"
                   "  --status\n"
                   "  --detect-json [pasta]  analisa e imprime candidatos em JSON, sem cadastrar\n"
                   "  --detect [--add]      procura saves no catálogo e em ports conhecidos\n"
                   "  --api                          sobe a API local (named pipe)\n"
                   "  --api-call <cmd>[:id]          conversa com a API\n"
                   "  --history <id>                 lista as revisoes na nuvem\n"
                   "  --restore <id> <rev>           restaura uma revisao e republica\n"
                   "  --launch <id> \"<jogo.exe>\" [args]   puxa o save e abre o jogo\n"
                   "  --set-exe <id> <processo.exe>  liga o save ao processo do jogo\n"
                   "  --rclone <remote:path> [rclone.exe]   usa rclone como transporte\n"
                   "  --rclone-test         testa a conexao com o remote\n"
                   "  --add <id> <name> <path>\n"
                   "  --init\n"
                   "no arguments = tray agent\n");
        }
        log_close();
        return rc;
    }

    /* ---- tray agent ---- */
    {
        HANDLE mutex = CreateMutexW(NULL, FALSE, L"SaveSync.Agent.SingleInstance");
        if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
            MessageBoxW(NULL, L"SaveSync ja esta em execucao (icone na bandeja).",
                        SS_APP_NAME, MB_OK | MB_ICONINFORMATION);
            return 0;
        }

        {
            WNDCLASSEXW wc;
            MSG msg;
            ZeroMemory(&wc, sizeof(wc));
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = wnd_proc;
            wc.hInstance = GetModuleHandleW(NULL);
            wc.lpszClassName = L"SaveSyncWindowClass";
            RegisterClassExW(&wc);

            g_hwnd = CreateWindowExW(0, L"SaveSyncWindowClass", SS_APP_NAME, 0, 0, 0, 0, 0,
                                     HWND_MESSAGE, NULL, GetModuleHandleW(NULL), NULL);
            if (!g_hwnd) return 1;

            ui_init();
            tray_init(g_hwnd);
            {
                wchar_t root[SS_PATH_MAX];
                app_webroot(root, SS_PATH_MAX);
                if (!preferences_get().start_minimized && !webui_show(root)) ui_show();
            }
            tray_balloon(L"SaveSync", L"Agente iniciado.", NIIF_INFO);
            for (i = 1; i < argc; i++) {
                wchar_t root[SS_PATH_MAX];
                if (wcscmp(argv[i], L"--window") == 0) ui_show();
                if (wcscmp(argv[i], L"--web") == 0) {
                    app_webroot(root, SS_PATH_MAX);
                    if (!webui_show(root)) ui_show();
                }
            }

            g_last_run = GetTickCount64();
            api_start();
            SetTimer(g_hwnd, IDT_HEARTBEAT, 1000, NULL);
            SetTimer(g_hwnd, IDT_GUARD, 2000, NULL);

            while (GetMessageW(&msg, NULL, 0, 0) > 0) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }

        if (mutex) CloseHandle(mutex);
    }

    api_stop();
    LOGI("SaveSync stopping");
    log_close();
    return 0;
}

/* ------------------------------------------------------------ entry points */

#ifdef SS_CONSOLE
int main(void) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    int rc;
    if (!argv) return 1;
    rc = app_main(argc, argv);
    LocalFree(argv);
    return rc;
}
#else
int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE prev, LPWSTR cmdline, int show) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    int rc;
    (void)hInst; (void)prev; (void)cmdline; (void)show;
    if (!argv) return 1;
    rc = app_main(argc, argv);
    LocalFree(argv);
    return rc;
}
#endif












void app_request_exit(void){if(g_hwnd)PostMessageW(g_hwnd,WM_COMMAND,IDM_EXIT,0);}
