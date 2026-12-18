#include "util.h"

#include <stdlib.h>
#include <locale.h>
#include <string.h>

#ifdef _WIN32
#include <shlobj.h>
#endif

#define SS_UTIL_PATH 1024

/* ------------------------------------------------------------------ logging */

static FILE* g_log = NULL;
static CRITICAL_SECTION g_log_lock;
static int g_log_lock_ready = 0;

void log_open(const wchar_t* path) {
    if (!g_log_lock_ready) {
        InitializeCriticalSection(&g_log_lock);
        g_log_lock_ready = 1;
    }
    setlocale(LC_CTYPE, ".ACP"); /* so %ls paths survive the narrow formatter */
    g_log = _wfopen(path, L"a");
}

void log_close(void) {
    if (g_log) { fclose(g_log); g_log = NULL; }
}

void log_msg(const char* level, const char* fmt, ...) {
    char line[2048];
    SYSTEMTIME st;
    int n;
    va_list ap;

    GetLocalTime(&st);
    n = _snprintf_s(line, sizeof(line), _TRUNCATE, "%04d-%02d-%02d %02d:%02d:%02d.%03d [%s] ",
                   st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, level);
    if (n < 0) n = 0;

    va_start(ap, fmt);
    _vsnprintf_s(line + n, sizeof(line) - n, _TRUNCATE, fmt, ap);
    va_end(ap);

    if (g_log_lock_ready) EnterCriticalSection(&g_log_lock);
    OutputDebugStringA(line);
    OutputDebugStringA("\r\n");
    if (g_log) {
        fputs(line, g_log);
        fputc('\n', g_log);
        fflush(g_log);
    } else {
        fprintf(stderr, "%s\n", line);
    }
    if (g_log_lock_ready) LeaveCriticalSection(&g_log_lock);
}

/* ------------------------------------------------------------ string builder */

void sb_init(SB* sb) {
    sb->cap = 256;
    sb->len = 0;
    sb->ok = 1;
    sb->buf = (char*)malloc(sb->cap);
    if (!sb->buf) { sb->ok = 0; sb->cap = 0; return; }
    sb->buf[0] = 0;
}

void sb_free(SB* sb) {
    free(sb->buf);
    sb->buf = NULL;
    sb->len = sb->cap = 0;
    sb->ok = 0;
}

void sb_reset(SB* sb) {
    sb->len = 0;
    if (sb->buf) sb->buf[0] = 0;
}

static int sb_reserve(SB* sb, size_t extra) {
    size_t need;
    char* nb;
    if (!sb->ok) return 0;
    need = sb->len + extra + 1;
    if (need <= sb->cap) return 1;
    while (sb->cap < need) sb->cap *= 2;
    nb = (char*)realloc(sb->buf, sb->cap);
    if (!nb) { sb->ok = 0; return 0; }
    sb->buf = nb;
    return 1;
}

void sb_putn(SB* sb, const char* s, size_t n) {
    if (!sb_reserve(sb, n)) return;
    memcpy(sb->buf + sb->len, s, n);
    sb->len += n;
    sb->buf[sb->len] = 0;
}

void sb_putc(SB* sb, char c) { sb_putn(sb, &c, 1); }
void sb_puts(SB* sb, const char* s) { sb_putn(sb, s, strlen(s)); }

void sb_printf(SB* sb, const char* fmt, ...) {
    char tmp[1024];
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = _vsnprintf_s(tmp, sizeof(tmp), _TRUNCATE, fmt, ap);
    va_end(ap);
    if (n < 0) n = (int)sizeof(tmp) - 1;
    sb_putn(sb, tmp, (size_t)n);
}

void sb_puts_json(SB* sb, const char* s) {
    const unsigned char* p = (const unsigned char*)s;
    while (*p) {
        switch (*p) {
            case '"':  sb_puts(sb, "\\\""); break;
            case '\\': sb_puts(sb, "\\\\"); break;
            case '\n': sb_puts(sb, "\\n"); break;
            case '\r': sb_puts(sb, "\\r"); break;
            case '\t': sb_puts(sb, "\\t"); break;
            default:
                if (*p < 0x20) sb_printf(sb, "\\u%04x", *p);
                else sb_putc(sb, (char)*p);
        }
        p++;
    }
}

/* ---------------------------------------------------------------- encodings */

wchar_t* u8_to_w(const char* s, wchar_t* out, int cch) {
    if (!out || cch <= 0) return out;
    out[0] = 0;
    if (!s) return out;
    MultiByteToWideChar(CP_UTF8, 0, s, -1, out, cch);
    out[cch - 1] = 0;
    return out;
}

char* w_to_u8(const wchar_t* s, char* out, int cb) {
    if (!out || cb <= 0) return out;
    out[0] = 0;
    if (!s) return out;
    WideCharToMultiByte(CP_UTF8, 0, s, -1, out, cb, NULL, NULL);
    out[cb - 1] = 0;
    return out;
}

/* --------------------------------------------------------------------- time */

void ft_now(FILETIME* out) { GetSystemTimeAsFileTime(out); }

int ft_cmp(const FILETIME* a, const FILETIME* b) {
    if (a->dwHighDateTime != b->dwHighDateTime)
        return a->dwHighDateTime < b->dwHighDateTime ? -1 : 1;
    if (a->dwLowDateTime != b->dwLowDateTime)
        return a->dwLowDateTime < b->dwLowDateTime ? -1 : 1;
    return 0;
}

/* parses 2026-10-28T13:00:00.1234567Z (or any ISO-8601 UTC prefix) */
int ft_parse_iso8601(const char* s, FILETIME* out) {
    SYSTEMTIME st;
    int y, mo, d, h, mi, se, i;
    unsigned long long frac = 0;
    int fracDigits = 0;

    if (!s) return 0;
    if (sscanf(s, "%4d-%2d-%2dT%2d:%2d:%2d", &y, &mo, &d, &h, &mi, &se) != 6) return 0;

    for (i = 19; s[i] == '.'; i++) {
        i++;
        while (s[i] >= '0' && s[i] <= '9') {
            if (fracDigits < 7) {
                frac = frac * 10 + (unsigned long long)(s[i] - '0');
                fracDigits++;
            }
            i++;
        }
        break;
    }
    while (fracDigits < 7) { frac *= 10; fracDigits++; }

    ZeroMemory(&st, sizeof(st));
    st.wYear = (WORD)y; st.wMonth = (WORD)mo; st.wDay = (WORD)d;
    st.wHour = (WORD)h; st.wMinute = (WORD)mi; st.wSecond = (WORD)se;
    st.wMilliseconds = 0;

    if (!SystemTimeToFileTime(&st, out)) return 0;
    {
        ULARGE_INTEGER ticks;
        ticks.LowPart = out->dwLowDateTime;
        ticks.HighPart = out->dwHighDateTime;
        ticks.QuadPart += frac;
        out->dwLowDateTime = ticks.LowPart;
        out->dwHighDateTime = ticks.HighPart;
    }
    return 1;
}

void ft_to_iso8601(const FILETIME* ft, char* out, int cb) {
    SYSTEMTIME st;
    ULARGE_INTEGER u;
    unsigned long long frac;

    u.LowPart = ft->dwLowDateTime;
    u.HighPart = ft->dwHighDateTime;
    frac = (u.QuadPart % 10000000ULL); /* 100ns ticks inside the second */

    FileTimeToSystemTime(ft, &st);
    _snprintf_s(out, cb, _TRUNCATE,
                "%04d-%02d-%02dT%02d:%02d:%02d.%07lluZ",
                st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, frac);
}

/* ---------------------------------------------------------------- filesystem */

int ss_file_exists(const wchar_t* path) {
    DWORD a = GetFileAttributesW(path);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

int ss_dir_exists(const wchar_t* path) {
    DWORD a = GetFileAttributesW(path);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

int ss_ensure_dir(const wchar_t* path) {
    wchar_t tmp[MAX_PATH * 2];
    size_t i, n;
    if (!path || !path[0]) return 0;
    if (ss_dir_exists(path)) return 1;

    n = wcslen(path);
    if (n >= MAX_PATH * 2) return 0;
    wcscpy_s(tmp, MAX_PATH * 2, path);

    for (i = 0; i < n; i++) {
        if (tmp[i] == L'\\' || tmp[i] == L'/') {
            wchar_t saved = tmp[i];
            if (i == 2 && tmp[1] == L':') continue; /* C:\ */
            tmp[i] = 0;
            if (tmp[0]) CreateDirectoryW(tmp, NULL);
            tmp[i] = saved;
        }
    }
    if (CreateDirectoryW(tmp, NULL) || GetLastError() == ERROR_ALREADY_EXISTS) return 1;
    return ss_dir_exists(tmp);
}

int ss_copy_file(const wchar_t* src, const wchar_t* dst) {
    if (CopyFileW(src, dst, FALSE)) return 1;
    LOGE("copy failed %lu: %ls -> %ls", GetLastError(), src, dst);
    return 0;
}

int ss_delete_file(const wchar_t* path) {
    if (DeleteFileW(path)) return 1;
    if (GetLastError() == ERROR_FILE_NOT_FOUND) return 1;
    return 0;
}

wchar_t* ss_path_join(const wchar_t* a, const wchar_t* b, wchar_t* out, int cch) {
    size_t n;
    if (!out || cch <= 0) return out;
    out[0] = 0;
    if (!a) a = L"";
    if (!b) b = L"";
    n = wcslen(a);
    _snwprintf_s(out, (size_t)cch, _TRUNCATE, L"%ls%ls%ls", a,
                 (n && a[n - 1] != L'\\' && a[n - 1] != L'/') ? L"\\" : L"", b);
    return out;
}

void ss_data_dir(wchar_t* out, int cch) {
    wchar_t base[MAX_PATH];
    DWORD override_len = GetEnvironmentVariableW(L"SAVESYNC_DATA_DIR", out, (DWORD)cch);
    if (override_len > 0 && override_len < (DWORD)cch) return;
    base[0] = 0;
    if (!SHGetSpecialFolderPathW(NULL, base, CSIDL_LOCAL_APPDATA, FALSE) || !base[0]) {
        DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH);
        if (n == 0) wcscpy_s(base, MAX_PATH, L".");
    }
    _snwprintf_s(out, (size_t)cch, _TRUNCATE, L"%ls\\SaveSync", base);
}

void ss_temp_file(const wchar_t* leaf, wchar_t* out, int cch) {
    wchar_t dir[SS_UTIL_PATH];
    wchar_t tmp[SS_UTIL_PATH];
    ss_data_dir(dir, SS_UTIL_PATH);
    ss_path_join(dir, L"tmp", tmp, SS_UTIL_PATH);
    ss_ensure_dir(tmp);
    ss_path_join(tmp, leaf, out, cch);
}

/* ------------------------------------------------------------- child process */

int ss_run(const wchar_t* cmdline, const wchar_t* logfile, DWORD* exit_code) {
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    SECURITY_ATTRIBUTES sa;
    HANDLE h_log = INVALID_HANDLE_VALUE;
    HANDLE h_null = INVALID_HANDLE_VALUE;
    wchar_t* cmd;
    size_t len;
    int ok = 1;
    DWORD code = (DWORD)-1;

    if (exit_code) *exit_code = code;
    if (!cmdline) return 0;

    len = wcslen(cmdline);
    cmd = (wchar_t*)malloc((len + 1) * sizeof(wchar_t));
    if (!cmd) return 0;
    wcscpy_s(cmd, len + 1, cmdline);

    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = NULL;
    sa.bInheritHandle = TRUE;

    if (logfile) {
        h_log = CreateFileW(logfile, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    }
    if (h_log != INVALID_HANDLE_VALUE) {
        h_null = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        si.dwFlags |= STARTF_USESTDHANDLES;
        si.hStdOutput = h_log;
        si.hStdError = h_log;
        si.hStdInput = h_null;
    }

    ZeroMemory(&pi, sizeof(pi));
    if (!CreateProcessW(NULL, cmd, NULL, NULL, h_log != INVALID_HANDLE_VALUE,
                        CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        LOGE("ss_run: CreateProcess failed (%lu) for %ls", GetLastError(), cmdline);
        ok = 0;
    } else {
        WaitForSingleObject(pi.hProcess, INFINITE);
        if (!GetExitCodeProcess(pi.hProcess, &code)) code = (DWORD)-1;
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }

    if (h_null != INVALID_HANDLE_VALUE) CloseHandle(h_null);
    if (h_log != INVALID_HANDLE_VALUE) CloseHandle(h_log);
    free(cmd);

    if (exit_code) *exit_code = code;
    return ok;
}

void ss_log_file(const wchar_t* path, const char* prefix) {
    FILE* f = _wfopen(path, L"rb");
    char buf[1024];
    size_t n, i;

    if (!f) return;
    n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;

    for (i = 0; i < n; i++) if (buf[i] == '\r' || buf[i] == '\n') buf[i] = ' ';
    while (n > 0 && buf[n - 1] == ' ') buf[--n] = 0;
    if (n > 0) LOGW("%s %s", prefix, buf);
}




HANDLE ss_engine_acquire(void) {
    HANDLE lock = CreateMutexW(NULL, FALSE, L"Local\\SaveSync.Engine");
    DWORD result;
    if (!lock) return NULL;
    result = WaitForSingleObject(lock, 120000);
    if (result == WAIT_OBJECT_0 || result == WAIT_ABANDONED) return lock;
    CloseHandle(lock);
    return NULL;
}
void ss_engine_release(HANDLE lock) {
    if (lock) { ReleaseMutex(lock); CloseHandle(lock); }
}
