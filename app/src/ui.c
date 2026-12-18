#include "game_catalog.h"
#include "ui.h"
#include "window_placement.h"
#include "app.h"
#include "util.h"
#include "sync.h"
#include "manifest.h"
#include "guard.h"

#include <commctrl.h>
#include <shellapi.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "comctl32.lib")

#define UI_CLASS   L"SaveSyncMainWindow"
#define IDC_LIST   2000
#define IDC_DETECT 2001
#define IDC_SYNC   2002
#define IDC_OPEN   2003
#define IDC_REFRESH 2004
#define IDC_STATUS 2005

static HWND g_win = NULL;
static HWND g_list = NULL;
static HWND g_status = NULL;
static HWND g_btn_detect, g_btn_sync, g_btn_open, g_btn_refresh;
static HFONT g_font = NULL;
static int g_ready = 0;

static void layout(HWND hwnd) {
    RECT rc;
    const int pad = 10, btn_h = 30, btn_w = 150, gap = 8, status_h = 22;
    int y;

    GetClientRect(hwnd, &rc);

    MoveWindow(g_btn_detect, pad, pad, btn_w, btn_h, TRUE);
    MoveWindow(g_btn_sync, pad + (btn_w + gap), pad, btn_w, btn_h, TRUE);
    MoveWindow(g_btn_refresh, pad + (btn_w + gap) * 2, pad, btn_w, btn_h, TRUE);
    MoveWindow(g_btn_open, pad + (btn_w + gap) * 3, pad, btn_w, btn_h, TRUE);

    y = pad + btn_h + gap;
    MoveWindow(g_list, pad, y, rc.right - pad * 2, rc.bottom - y - status_h - pad, TRUE);
    MoveWindow(g_status, pad, rc.bottom - status_h - 2, rc.right - pad * 2, status_h, TRUE);
}

static const wchar_t* status_label(SyncStatus st) {
    switch (st) {
        case SYNC_NEEDS_DOWNLOAD: return L"Baixar";
        case SYNC_NEEDS_UPLOAD:   return L"Enviar";
        case SYNC_IN_SYNC:        return L"Em dia";
        case SYNC_UNSET_DIR:      return L"Sem pasta";
        default:                  return L"Desconhecido";
    }
}

void ui_refresh(void) {
    Config* c = app_config();
    int i;
    wchar_t buf[256];

    if (!g_list) return;

    SendMessageW(g_list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(g_list);

    for (i = 0; i < c->game_count; i++) {
        Game* g = &c->games[i];
        ScanResult scan;
        GameMeta meta;
        SyncStatus st;
        LVITEMW item;
        wchar_t size[64];
        wchar_t wname[160];

        scan_dir(g->path, &scan);
        if (!state_read_meta(c, g->id, &meta)) memset(&meta, 0, sizeof(meta));
        st = sync_game_status(c, g, &scan, &meta);

        /* names are stored as UTF-8; the list control is Unicode */
        {char display[128];catalog_display_name(g->name[0]?g->name:"Jogo não identificado",display,sizeof(display));u8_to_w(display,wname,160);}

        ZeroMemory(&item, sizeof(item));
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = i;
        item.lParam = (LPARAM)i;
        item.pszText = wname;
        ListView_InsertItem(g_list, &item);

        ListView_SetItemText(g_list, i, 1,
                              (LPWSTR)(guard_is_running(i) ? L"Jogando" : status_label(st)));
        {
            wchar_t wexe[96];
            u8_to_w(g->exe[0] ? g->exe : "-", wexe, 96);
            ListView_SetItemText(g_list, i, 2, wexe);
        }
        ListView_SetItemText(g_list, i, 3, g->path);
        _snwprintf_s(size, 64, _TRUNCATE, L"%lld KB", scan.bytes / 1024);
        (void)size;
    }

    SendMessageW(g_list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_list, NULL, TRUE);

    _snwprintf_s(buf, 256, _TRUNCATE, L"%d jogo(s)  -  duplo clique abre a pasta do save",
                 c->game_count);
    SetWindowTextW(g_status, buf);
    InvalidateRect(g_status, NULL, TRUE);
}

/* --------------------------------------------------------------- detection */

static int taken_by_name(const char* name) {
    Config* c = app_config();
    int i;
    for (i = 0; i < c->game_count; i++) {
        if (_stricmp(c->games[i].name, name) == 0) return 1;
        if (_stricmp(c->games[i].id, name) == 0) return 1;
    }
    return 0;
}

static void do_detect(void) {
    Config* c = app_config();
    wchar_t mpath[SS_PATH_MAX];
    Suggestion* s;
    int n, i, added = 0;
    wchar_t msg[256];

    app_manifest_path(mpath, SS_PATH_MAX);
    if (!ss_file_exists(mpath)) {
        MessageBoxW(g_win,
                    L"manifest.bin nao encontrado.\n\n"
                    L"Gere com: node tools/make-manifest.mjs manifest.yaml app\\data\\manifest.bin",
                    L"SaveSync", MB_OK | MB_ICONWARNING);
        return;
    }

    s = (Suggestion*)calloc(64, sizeof(Suggestion));
    if (!s) return;

    SetCursor(LoadCursorW(NULL, IDC_WAIT));
    n = manifest_detect(mpath, s, 64, taken_by_name);
    SetCursor(LoadCursorW(NULL, IDC_ARROW));

    if (n < 0) {
        MessageBoxW(g_win, L"Nao foi possivel ler o manifest.bin.", L"SaveSync", MB_OK | MB_ICONERROR);
        free(s);
        return;
    }

    for (i = 0; i < n && c->game_count < SS_MAX_GAMES; i++) {
        Game* g = &c->games[c->game_count];
        if (taken_by_name(s[i].name)) continue;

        memset(g, 0, sizeof(*g));
        app_slug(s[i].name, g->id, sizeof(g->id));
        _snprintf_s(g->name, sizeof(g->name), _TRUNCATE, "%s", s[i].name);
        wcsncpy_s(g->path, SS_PATH_MAX, s[i].path, _TRUNCATE);
        _snprintf_s(g->exe, sizeof(g->exe), _TRUNCATE, "%s", s[i].exe);
        g->auto_sync = 1;
        c->game_count++;
        added++;
    }
    free(s);

    if (added > 0) { guard_reset(); cfg_save(c); }
    ui_refresh();

    _snwprintf_s(msg, 256, _TRUNCATE, L"%d jogo(s) adicionado(s) a partir de %d detectado(s).",
                 added, n);
    MessageBoxW(g_win, msg, L"SaveSync", MB_OK | MB_ICONINFORMATION);
}

static void do_sync(void) {
    Config* c = app_config();
    SyncReport rep;
    wchar_t msg[256];

    SetCursor(LoadCursorW(NULL, IDC_WAIT));
    rep = sync_run(c, 0);
    SetCursor(LoadCursorW(NULL, IDC_ARROW));
    ui_refresh();

    _snwprintf_s(msg, 256, _TRUNCATE,
                 L"Enviados: %d\nBaixados: %d\nEm dia: %d\nFalhas: %d",
                 rep.uploaded, rep.downloaded, rep.in_sync, rep.failed);
    MessageBoxW(g_win, msg, L"Sincronizacao", MB_OK | (rep.failed ? MB_ICONWARNING : MB_ICONINFORMATION));
}

static void do_open_folder(void) {
    int sel = ListView_GetNextItem(g_list, -1, LVNI_SELECTED);
    Config* c = app_config();

    if (sel < 0 || sel >= c->game_count) {
        wchar_t dir[SS_PATH_MAX];
        ss_data_dir(dir, SS_PATH_MAX);
        ShellExecuteW(NULL, L"open", dir, NULL, NULL, SW_SHOWNORMAL);
        return;
    }
    if (ss_dir_exists(c->games[sel].path))
        ShellExecuteW(NULL, L"open", c->games[sel].path, NULL, NULL, SW_SHOWNORMAL);
    else
        MessageBoxW(g_win, L"A pasta deste jogo nao existe.", L"SaveSync", MB_OK | MB_ICONWARNING);
}

/* ------------------------------------------------------------------ window */

static void on_create(HWND hwnd) {
    LVCOLUMNW col;
    const int widths[4] = { 230, 100, 150, 500 };
    const wchar_t* titles[4] = { L"Jogo", L"Status", L"Processo", L"Pasta do save" };
    int i;

    g_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

    g_btn_detect  = CreateWindowExW(0, L"BUTTON", L"Detectar jogos", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                    0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_DETECT, NULL, NULL);
    g_btn_sync    = CreateWindowExW(0, L"BUTTON", L"Sincronizar agora", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                    0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_SYNC, NULL, NULL);
    g_btn_refresh = CreateWindowExW(0, L"BUTTON", L"Atualizar", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                    0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_REFRESH, NULL, NULL);
    g_btn_open    = CreateWindowExW(0, L"BUTTON", L"Abrir pasta", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                    0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_OPEN, NULL, NULL);

    g_list = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                             WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL |
                             LVS_SHOWSELALWAYS | LVS_NOSORTHEADER,
                             0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_LIST, NULL, NULL);
    ListView_SetExtendedListViewStyle(g_list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_GRIDLINES);

    ZeroMemory(&col, sizeof(col));
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    for (i = 0; i < 4; i++) {
        col.iSubItem = i;
        col.cx = widths[i];
        col.pszText = (LPWSTR)titles[i];
        ListView_InsertColumn(g_list, i, &col);
    }

    g_status = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT,
                               0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_STATUS, NULL, NULL);

    SendMessageW(g_btn_detect, WM_SETFONT, (WPARAM)g_font, TRUE);
    SendMessageW(g_btn_sync, WM_SETFONT, (WPARAM)g_font, TRUE);
    SendMessageW(g_btn_refresh, WM_SETFONT, (WPARAM)g_font, TRUE);
    SendMessageW(g_btn_open, WM_SETFONT, (WPARAM)g_font, TRUE);
    SendMessageW(g_list, WM_SETFONT, (WPARAM)g_font, TRUE);
    SendMessageW(g_status, WM_SETFONT, (WPARAM)g_font, TRUE);

    layout(hwnd);
}

static LRESULT CALLBACK ui_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            on_create(hwnd);
            return 0;

        case WM_SIZE:
            if (g_list) layout(hwnd);
            return 0;

        case WM_GETMINMAXINFO: {
            MINMAXINFO* mm = (MINMAXINFO*)lp;
            mm->ptMinTrackSize.x = 720;
            mm->ptMinTrackSize.y = 420;
            return 0;
        }

        case WM_COMMAND:
            switch (LOWORD(wp)) {
                case IDC_DETECT:  do_detect(); break;
                case IDC_SYNC:    do_sync(); break;
                case IDC_REFRESH: ui_refresh(); break;
                case IDC_OPEN:    do_open_folder(); break;
            }
            return 0;

        case WM_NOTIFY: {
            NMHDR* nh = (NMHDR*)lp;
            if (nh->idFrom == IDC_LIST && nh->code == NM_DBLCLK) {
                do_open_folder();
                return 0;
            }
            break;
        }

        case WM_CLOSE:
            ShowWindow(hwnd, SW_HIDE); /* keep the tray agent alive */
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void ui_init(void) {
    WNDCLASSEXW wc;
    INITCOMMONCONTROLSEX icc;

    if (g_ready) return;

    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&icc);

    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = ui_proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = UI_CLASS;
    wc.hIcon = app_icon();
    wc.hIconSm = app_icon();
    RegisterClassExW(&wc);

    g_ready = 1;
}

void ui_show(void) {
    if (!g_ready) ui_init();

    if (!g_win) {
        RECT initial_work=ss_initial_window_work_area();
        RECT initial=ss_initial_window_bounds(initial_work,GetDpiForSystem());
        g_win = CreateWindowExW(0, UI_CLASS, L"SaveSync - saves",
                                WS_OVERLAPPEDWINDOW,
                                initial.left, initial.top, initial.right-initial.left, initial.bottom-initial.top,
                                NULL, NULL, GetModuleHandleW(NULL), NULL);
        if (!g_win) return;
        initial=ss_initial_window_bounds(initial_work,GetDpiForWindow(g_win));
        SetWindowPos(g_win,NULL,initial.left,initial.top,initial.right-initial.left,initial.bottom-initial.top,SWP_NOZORDER|SWP_NOACTIVATE);
    }

    ShowWindow(g_win, SW_SHOW);
    SetForegroundWindow(g_win);
    ui_refresh();
}

void ui_hide(void) {
    if (g_win) ShowWindow(g_win, SW_HIDE);
}

int ui_is_open(void) {
    return g_win && IsWindowVisible(g_win);
}



