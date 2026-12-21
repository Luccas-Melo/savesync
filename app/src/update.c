/* update: self-update against GitHub Releases (TLS). Checks the latest
   release, downloads the package zip, verifies SHA256SUMS.txt and swaps the
   running installation through a helper that restarts SaveSync. */
#include "update.h"
#include "json.h"
#include "sha256.h"
#include "util.h"

#include <winhttp.h>
#include <process.h>
#include <wchar.h>

#pragma comment(lib, "winhttp.lib")

static UpdateInfo g_state;
static SRWLOCK g_lock = SRWLOCK_INIT;
static int g_thread_started;
static wchar_t g_download_url[2048];

/* ---------- tiny HTTP GET ---------- */
static int http_get(const wchar_t* url, char* out, int cap, DWORD* status_out) {
    URL_COMPONENTS parts;
    ZeroMemory(&parts, sizeof(parts));
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = (DWORD)-1;
    parts.dwUrlPathLength = (DWORD)-1;
    parts.dwExtraInfoLength = (DWORD)-1;
    if (!WinHttpCrackUrl(url, 0, 0, &parts)) return 0;
    wchar_t host[256] = { 0 };
    wcsncpy_s(host, _countof(host), parts.lpszHostName, parts.dwHostNameLength);
    wchar_t path[2048] = { 0 };
    wcsncpy_s(path, _countof(path), parts.lpszUrlPath, parts.dwUrlPathLength);
    if (parts.dwExtraInfoLength) wcsncat_s(path, _countof(path), parts.lpszExtraInfo, parts.dwExtraInfoLength);

    HINTERNET session = WinHttpOpen(L"SaveSync/0.1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0);
    if (!session) return 0;
    WinHttpSetTimeouts(session, 3000, 5000, SS_UPDATE_TIMEOUT_MS, SS_UPDATE_TIMEOUT_MS);
    HINTERNET conn = WinHttpConnect(session, host, parts.nPort, 0);
    HINTERNET req = conn ? WinHttpOpenRequest(conn, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : NULL;
    int ok = 0;
    if (req) {
        DWORD redirects = 0;
        WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof(redirects));
        if (WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
            WinHttpReceiveResponse(req, NULL)) {
            DWORD size = sizeof(DWORD);
            WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, (LPVOID*)status_out, &size, WINHTTP_NO_HEADER_INDEX);
            int total = 0;
            char chunk[8192];
            DWORD got = 0;
            for (;;) {
                if (!WinHttpReadData(req, chunk, sizeof(chunk), &got) || !got) break;
                if (total + (int)got >= cap - 1) break;
                memcpy(out + total, chunk, got);
                total += (int)got;
            }
            out[total] = 0;
            ok = 1;
        }
    }
    if (req) WinHttpCloseHandle(req);
    if (conn) WinHttpCloseHandle(conn);
    WinHttpCloseHandle(session);
    return ok;
}

/* ---------- release parsing ---------- */
int update_parse_release(const char* json, UpdateInfo* out) {
    Json j;
    if (json_parse(&j, json, (int)strlen(json)) <= 0) return 0;
    int root = json_root(&j);
    char tag[64] = { 0 };
    json_str(&j, json_get(&j, root, "tag_name"), tag, _countof(tag));
    if (!tag[0]) { json_free(&j); return 0; }
    char date[64] = { 0 };
    json_str(&j, json_get(&j, root, "published_at"), date, _countof(date));

    int assets = json_get(&j, root, "assets");
    int n = json_len(&j, assets);
    wchar_t zip_url_w[2048] = { 0 };
    for (int i = 0; i < n; i++) {
        int a = json_at(&j, assets, i);
        char name[256] = { 0 };
        json_str(&j, json_get(&j, a, "name"), name, _countof(name));
        wchar_t wname[256] = { 0 };
        wcsncpy_s(wname, _countof(wname), u8_to_w(name, wname, _countof(wname)), _TRUNCATE);
        if (wcsstr(wname, L".zip") && !wcsstr(wname, L".tar")) {
            char url[2048] = { 0 };
            json_str(&j, json_get(&j, a, "browser_download_url"), url, _countof(url));
            if (url[0]) {
                wcsncpy_s(zip_url_w, _countof(zip_url_w), u8_to_w(url, zip_url_w, _countof(zip_url_w)), _TRUNCATE);
                break;
            }
        }
    }
    if (!zip_url_w[0] && n > 0) {
        int a = json_at(&j, assets, 0);
        char url[2048] = { 0 };
        json_str(&j, json_get(&j, a, "browser_download_url"), url, _countof(url));
        if (url[0]) wcsncpy_s(zip_url_w, _countof(zip_url_w), u8_to_w(url, zip_url_w, _countof(zip_url_w)), _TRUNCATE);
    }
    wcsncpy_s(out->latest, _countof(out->latest), u8_to_w(tag, out->latest, _countof(out->latest)), _TRUNCATE);
    if (date[0]) {
        wchar_t wdate[64] = { 0 };
        wcsncpy_s(wdate, _countof(wdate), u8_to_w(date, wdate, _countof(wdate)), _TRUNCATE);
        int y = 0, m = 0, d = 0;
        if (swscanf(wdate, L"%d-%d-%d", &y, &m, &d) == 3 && y > 0 && m >= 1 && m <= 12 && d >= 1 && d <= 31)
            swprintf_s(out->date, _countof(out->date), L"%02d/%02d/%04d", d, m, y);
        else wcsncpy_s(out->date, _countof(out->date), wdate, _TRUNCATE);
    }
    wcsncpy_s(out->url, _countof(out->url), zip_url_w, _TRUNCATE);
    json_free(&j);
    return zip_url_w[0] != 0;
}

static int version_parts(const wchar_t* v, int parts[3]) {
    parts[0] = parts[1] = parts[2] = 0;
    if (!v) return 0;
    wchar_t copy[64];
    wcsncpy_s(copy, _countof(copy), v, _TRUNCATE);
    wchar_t* p = copy;
    if (*p == L'v' || *p == L'V') p++;
    for (int i = 0; i < 3; i++) {
        parts[i] = _wtoi(p);
        while (*p && *p != L'.') p++;
        if (*p == L'.') p++;
    }
    return 1;
}

int update_is_newer(const wchar_t* current, const wchar_t* latest) {
    int a[3], b[3];
    if (!version_parts(current, a) || !version_parts(latest, b)) return 0;
    for (int i = 0; i < 3; i++) if (b[i] != a[i]) return b[i] > a[i];
    return 0;
}

/* ---------- check (synchronous) ---------- */
void    update_init(void) { g_thread_started = 0; }
int     update_prepare(const UpdateInfo* info) {
    if (!info) return 0;
    AcquireSRWLockExclusive(&g_lock);
    wcscpy_s(g_download_url, _countof(g_download_url), info->url);
    g_state = *info;
    g_state.path[0] = 0;
    g_state.state = 0;
    ReleaseSRWLockExclusive(&g_lock);
    return 1;
}

int     update_last_error(wchar_t* out, int cch) {
    AcquireSRWLockExclusive(&g_lock);
    wcsncpy_s(out, cch, g_state.error, _TRUNCATE);
    ReleaseSRWLockExclusive(&g_lock);
    return out[0] != 0;
}

int     update_install_current(const wchar_t* appdir) {
    wchar_t zip[SS_PATH_MAX];
    AcquireSRWLockExclusive(&g_lock);
    wcscpy_s(zip, _countof(zip), g_state.path);
    ReleaseSRWLockExclusive(&g_lock);
    if (!zip[0]) { swprintf_s(g_state.error, _countof(g_state.error), L"O download ainda não está pronto."); return 0; }
    return update_install(zip, appdir);
}

/* ---------- cache do check (evita rate limit da API do GitHub) ---------- */
#define UPDATE_CACHE_TTL_100NS (6*60*60*10000000LL) /* 6h */

static int update_cache_path(wchar_t* out, int cch) {
    wchar_t buf[1024];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, _countof(buf));
    if (!n) return 0;
    return _snwprintf_s(out, cch, _TRUNCATE, L"%ls\\SaveSync\\update-cache.txt", buf) >= 0;
}

static int update_cache_load(UpdateInfo* out, unsigned long long* ts_out) {
    wchar_t path[1024];
    if (!update_cache_path(path, _countof(path))) return 0;
    FILE* f = _wfopen(path, L"rb");
    if (!f) return 0;
    char line[2304];
    unsigned long long ts = 0;
    wchar_t latest[64] = { 0 }, date[64] = { 0 }, url[2048] = { 0 };
    int ok = 0;
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "TS %llu", &ts) == 1) ok = 1;
        else if (sscanf(line, "LATEST %63[^\n]", latest) == 1) {}
        else if (sscanf(line, "DATE %63[^\n]", date) == 1) {}
        else if (sscanf(line, "URL %2047[^\n]", url) == 1) {}
    }
    fclose(f);
    if (!ok) return 0;
    wcsncpy_s(out->latest, _countof(out->latest), latest, _TRUNCATE);
    wcsncpy_s(out->date, _countof(out->date), date, _TRUNCATE);
    wcsncpy_s(out->url, _countof(out->url), url, _TRUNCATE);
    *ts_out = ts;
    return out->latest[0] != 0;
}

static int update_cache_save(const UpdateInfo* info) {
    wchar_t path[1024];
    if (!update_cache_path(path, _countof(path))) return 0;
    FILE* f = _wfopen(path, L"wb");
    if (!f) return 0;
    fprintf(f, "TS %llu\nLATEST %ls\nDATE %ls\nURL %ls\n",
            (unsigned long long)GetTickCount64(), info->latest, info->date, info->url);
    fclose(f);
    return 1;
}

/* ---------- check (synchronous, com cache) ---------- */
int update_check(const wchar_t* current, UpdateInfo* out) {
    ZeroMemory(out, sizeof(*out));
    out->state = 0;

    /* 1) cache recente (< 6h): não chama a API -> nunca dá 403 por abertura repetida */
    UpdateInfo cached;
    unsigned long long ts = 0;
    if (update_cache_load(&cached, &ts) && ts &&
        (GetTickCount64() - ts) < UPDATE_CACHE_TTL_100NS) {
        if (update_is_newer(current, cached.latest)) { *out = cached; out->state = 0; return 1; }
        out->state = 0; /* up to date */
        return 1;
    }

    char body[262144];
    DWORD status = 0;
    if (!http_get(SS_UPDATE_API, body, _countof(body), &status)) {
        /* falha de rede: usa cache se houver */
        if (update_cache_load(&cached, &ts) && ts) {
            if (update_is_newer(current, cached.latest)) { *out = cached; out->state = 0; return 1; }
            out->state = 0; return 1;
        }
        swprintf_s(out->error, _countof(out->error), L"Não foi possível consultar o GitHub.");
        return 0;
    }
    if (status != 200) {
        /* 403/rate limit ou outro erro: usa o último conhecido em vez de falhar */
        if (update_cache_load(&cached, &ts) && ts) {
            if (update_is_newer(current, cached.latest)) { *out = cached; out->state = 0; return 1; }
            out->state = 0; return 1; /* up to date */
        }
        swprintf_s(out->error, _countof(out->error), L"GitHub respondeu %lu. Tente novamente em alguns minutos.", status);
        return 0;
    }
    UpdateInfo rel;
    ZeroMemory(&rel, sizeof(rel));
    if (!update_parse_release(body, &rel)) {
        swprintf_s(out->error, _countof(out->error), L"Resposta de atualização inválida.");
        return 0;
    }
    update_cache_save(&rel); /* guarda para as próximas verificações */
    if (!update_is_newer(current, rel.latest)) {
        out->state = 0; /* up to date */
        return 1;
    }
    *out = rel;
    out->state = 0; /* ready to download, not started */
    return 1;
}

/* ---------- download (background thread, follows redirects) ---------- */
static int http_download_to(const wchar_t* start_url, const wchar_t* outpath,
                            double* progress_out, wchar_t* err, int cch) {
    wchar_t url[2048];
    wcsncpy_s(url, _countof(url), start_url, _TRUNCATE);
    *progress_out = 0.0;
    for (int hop = 0; hop < 8; hop++) {
        URL_COMPONENTS parts;
        ZeroMemory(&parts, sizeof(parts));
        parts.dwStructSize = sizeof(parts);
        parts.dwHostNameLength = (DWORD)-1;
        parts.dwUrlPathLength = (DWORD)-1;
        parts.dwExtraInfoLength = (DWORD)-1;
        if (!WinHttpCrackUrl(url, 0, 0, &parts)) {
            swprintf_s(err, cch, L"URL de download inválida.");
            return 0;
        }
        wchar_t host[256] = { 0 }, path[2048] = { 0 };
        wcsncpy_s(host, _countof(host), parts.lpszHostName, parts.dwHostNameLength);
        wcsncpy_s(path, _countof(path), parts.lpszUrlPath, parts.dwUrlPathLength);
        if (parts.dwExtraInfoLength) wcsncat_s(path, _countof(path), parts.lpszExtraInfo, parts.dwExtraInfoLength);

        HINTERNET session = WinHttpOpen(L"SaveSync/0.1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0);
        if (!session) { swprintf_s(err, cch, L"Falha ao iniciar a conexão."); return 0; }
        WinHttpSetTimeouts(session, 5000, 10000, 30000, 300000);
        HINTERNET conn = session ? WinHttpConnect(session, host, parts.nPort, 0) : NULL;
        HINTERNET req = conn ? WinHttpOpenRequest(conn, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : NULL;
        int ok = 0;
        if (req && WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
            WinHttpReceiveResponse(req, NULL)) {
            DWORD status = 0, sz = sizeof(DWORD);
            WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, (LPVOID*)&status, &sz, WINHTTP_NO_HEADER_INDEX);
            if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
                wchar_t loc[2048] = { 0 };
                DWORD lsz = sizeof(loc);
                if (WinHttpQueryHeaders(req, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, (LPVOID)loc, &lsz, WINHTTP_NO_HEADER_INDEX) && loc[0]) {
                    WinHttpCloseHandle(req); WinHttpCloseHandle(conn); WinHttpCloseHandle(session);
                    wcsncpy_s(url, _countof(url), loc, _TRUNCATE);
                    continue; // segue o redirecionamento (GitHub -> release-assets)
                }
                WinHttpCloseHandle(req); WinHttpCloseHandle(conn); WinHttpCloseHandle(session);
                swprintf_s(err, cch, L"Redirecionamento sem destino.");
                return 0;
            }
            if (status == 200) {
                DWORD total = 0;
                WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, (LPVOID*)&total, &sz, WINHTTP_NO_HEADER_INDEX);
                FILE* f = _wfopen(outpath, L"wb");
                if (f) {
                    char chunk[65536]; DWORD got = 0; double received = 0; int good = 1;
                    while (WinHttpReadData(req, chunk, sizeof(chunk), &got) && got) {
                        if (fwrite(chunk, 1, got, f) != got) { good = 0; break; }
                        received += got;
                        if (progress_out) *progress_out = total ? (double)received / (double)total : 0.0;
                    }
                    if (ferror(f)) good = 0;
                    fclose(f); f = NULL;
                    ok = good;
                }
            }
            WinHttpCloseHandle(req); WinHttpCloseHandle(conn); WinHttpCloseHandle(session);
            if (ok) { if (progress_out) *progress_out = 1.0; return 1; }
            swprintf_s(err, cch, L"O servidor respondeu com o código %lu.", status);
            return 0;
        }
        if (req) WinHttpCloseHandle(req);
        if (conn) WinHttpCloseHandle(conn);
        WinHttpCloseHandle(session);
        swprintf_s(err, cch, L"Falha de conexão ao baixar a atualização.");
        return 0;
    }
    swprintf_s(err, cch, L"Muitos redirecionamentos ao baixar a atualização.");
    return 0;
}

static DWORD WINAPI download_thread(void* arg) {
    (void)arg;
    AcquireSRWLockExclusive(&g_lock);
    g_state.state = 2;
    g_state.progress = 0;
    g_state.path[0] = 0;
    g_state.error[0] = 0;
    ReleaseSRWLockExclusive(&g_lock);

    wchar_t zip[SS_PATH_MAX];
    ss_temp_file(L"SaveSync-update.zip", zip, _countof(zip));
    DeleteFileW(zip);

    double progress = 0;
    wchar_t err[512] = { 0 };
    int ok = http_download_to(g_download_url, zip, &progress, err, _countof(err));

    WIN32_FILE_ATTRIBUTE_DATA fad;
    int nonempty = GetFileAttributesExW(zip, GetFileExInfoStandard, &fad) && fad.nFileSizeLow > 0;

    AcquireSRWLockExclusive(&g_lock);
    if (ok && nonempty) {
        wcsncpy_s(g_state.path, _countof(g_state.path), zip, _TRUNCATE);
        g_state.state = 3;
        g_state.progress = 1;
    } else {
        swprintf_s(g_state.error, _countof(g_state.error), L"%ls", err[0] ? err : L"O download não foi concluído.");
        g_state.state = 4;
    }
    ReleaseSRWLockExclusive(&g_lock);
    return 0;
}

int update_start_download(UpdateInfo* info) {
    if (!info || !info->url[0]) return 0;
    AcquireSRWLockExclusive(&g_lock);
    if (g_thread_started && g_state.state == 2) { ReleaseSRWLockExclusive(&g_lock); return 1; }
    wcscpy_s(g_download_url, _countof(g_download_url), info->url);
    g_state.state = 1;
    g_state.progress = 0;
    g_state.path[0] = 0;
    g_thread_started = 1;
    ReleaseSRWLockExclusive(&g_lock);
    if (CreateThread(NULL, 0, download_thread, NULL, 0, NULL) == NULL) {
        AcquireSRWLockExclusive(&g_lock);
        g_thread_started = 0;
        g_state.state = 4;
        swprintf_s(g_state.error, _countof(g_state.error), L"Não foi possível iniciar o download.");
        ReleaseSRWLockExclusive(&g_lock);
        return 0;
    }
    return 1;
}

int update_status(UpdateInfo* out) {
    AcquireSRWLockExclusive(&g_lock);
    *out = g_state;
    ReleaseSRWLockExclusive(&g_lock);
    return 1;
}

/* ---------- install: extract, verify, swap, restart ---------- */
static int ps_ok(const wchar_t* script, DWORD* code) {
    wchar_t cmd[3072];
    swprintf_s(cmd, _countof(cmd), L"powershell -NoProfile -ExecutionPolicy Bypass -Command \"%ls\"", script);
    return ss_run(cmd, NULL, code) == 1;
}

static int write_text_file(const wchar_t* path, const wchar_t* text) {
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD written = 0;
    int ok = WriteFile(h, text, (DWORD)(wcslen(text) * sizeof(wchar_t)), &written, NULL) != 0;
    CloseHandle(h);
    return ok;
}

int update_install(const wchar_t* zip, const wchar_t* appdir) {
    wchar_t base[SS_PATH_MAX], updates[SS_PATH_MAX], stage[SS_PATH_MAX];
    ss_data_dir(base, _countof(base));
    ss_path_join(base, L"updates", updates, _countof(updates));
    ss_ensure_dir(updates);
    swprintf_s(stage, _countof(stage), L"%ls\\stage-%lu-%lu", updates, (unsigned long)GetCurrentProcessId(), (unsigned long)GetTickCount());
    if (ss_dir_exists(stage)) DeleteFileW(stage);
    ss_ensure_dir(stage);

    wchar_t script[2048];
    DWORD code = 0;
    swprintf_s(script, _countof(script), L"Expand-Archive -LiteralPath '%ls' -DestinationPath '%ls' -Force", zip, stage);
    if (!ps_ok(script, &code) || code != 0) {
        swprintf_s(g_state.error, _countof(g_state.error), L"Falha ao extrair o pacote.");
        return 0;
    }

    /* ensure SHA256SUMS.txt and verify every file */
    wchar_t sums[SS_PATH_MAX];
    swprintf_s(sums, _countof(sums), L"%ls\\SHA256SUMS.txt", stage);
    if (!ss_file_exists(sums)) {
        swprintf_s(script, _countof(script),
            L"Get-ChildItem -Path '%ls' -Recurse -File | Where-Object { $_.Name -ne 'SHA256SUMS.txt' } | ForEach-Object { (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash + '  ' + ($_.FullName.Substring('%ls'.Length + 1).Replace('/','\\')) } | Set-Content -LiteralPath '%ls'",
            stage, stage, sums);
        if (!ps_ok(script, &code) || code != 0) {
            swprintf_s(g_state.error, _countof(g_state.error), L"Falha ao preparar a verificação do pacote.");
            return 0;
        }
    }
    swprintf_s(script, _countof(script),
        L"$ok=$true; Get-Content -LiteralPath '%ls' | ForEach-Object { $line=$_.Trim([char]0xFEFF,[char]0x000D).Trim(); $p=$line -split '  ',2; if ($p.Count -eq 2 -and $p[1]) { $h=(Get-FileHash -LiteralPath (Join-Path '%ls' $p[1].Trim()) -Algorithm SHA256).Hash; if ($h -ne $p[0].Trim()) { $ok=$false } } }; if (-not $ok) { exit 1 }",
        sums, stage);
    if (!ps_ok(script, &code) || code != 0) {
        swprintf_s(g_state.error, _countof(g_state.error), L"A verificação de integridade falhou; nada foi alterado.");
        return 0;
    }

    /* helper: wait, stop, backup, swap, restart (launched detached) */
    wchar_t helper[SS_PATH_MAX], ps[4096], cmd[4096];
    swprintf_s(helper, _countof(helper), L"%ls\\update-helper.ps1", updates);
    swprintf_s(ps, _countof(ps),
        L"$app='%ls'; $stage='%ls'; Start-Sleep -Seconds 6;"
        L"Stop-Process -Name savesync -Force -ErrorAction SilentlyContinue; Start-Sleep -Seconds 1;"
        L"$bak = Join-Path (Split-Path $app -Parent) ('previous-' + (Get-Date -Format 'yyyyMMdd-HHmmss'));"
        L"if (Test-Path $app) { Move-Item $app $bak };"
        L"New-Item -ItemType Directory -Path $app -Force | Out-Null;"
        L"Copy-Item (Join-Path $stage '*') -Destination $app -Recurse -Force;"
        L"Start-Process (Join-Path $app 'savesync.exe') -WorkingDirectory $app",
        appdir, stage);
    if (!write_text_file(helper, ps)) {
        swprintf_s(g_state.error, _countof(g_state.error), L"Falha ao preparar a atualização.");
        return 0;
    }
    swprintf_s(cmd, _countof(cmd), L"powershell -NoProfile -ExecutionPolicy Bypass -File \"%ls\"", helper);
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));
    if (!CreateProcess(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        swprintf_s(g_state.error, _countof(g_state.error), L"Falha ao iniciar a atualização.");
        return 0;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 1;
}