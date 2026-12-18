/* util: logging, string builder, encodings, time conversion, file helpers.
 * Portable C99; Win32 for now, POSIX shims to be added for the Deck build. */
#pragma once
#ifndef SS_UTIL_H
#define SS_UTIL_H

#ifdef _WIN32
#include <windows.h>
#endif
#include <stdio.h>
#include <stdarg.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- logging ---- */
void log_open(const wchar_t* path);
void log_close(void);
void log_msg(const char* level, const char* fmt, ...);
#define LOGI(...) log_msg("INFO ", __VA_ARGS__)
#define LOGW(...) log_msg("WARN ", __VA_ARGS__)
#define LOGE(...) log_msg("ERROR", __VA_ARGS__)

/* ---- string builder ---- */
typedef struct {
    char* buf;
    size_t len;
    size_t cap;
    int ok; /* 0 once an allocation failed */
} SB;

void sb_init(SB* sb);
void sb_free(SB* sb);
void sb_reset(SB* sb);
void sb_putc(SB* sb, char c);
void sb_putn(SB* sb, const char* s, size_t n);
void sb_puts(SB* sb, const char* s);
void sb_printf(SB* sb, const char* fmt, ...);
/* appends s escaped for a JSON string body (no surrounding quotes) */
void sb_puts_json(SB* sb, const char* s);

/* ---- encodings ---- */
/* utf8 -> wide; returns out. truncated safely. */
wchar_t* u8_to_w(const char* s, wchar_t* out, int cch);
/* wide -> utf8 */
char* w_to_u8(const wchar_t* s, char* out, int cb);

/* ---- time (FILETIME is the single time currency) ---- */
#ifdef _WIN32
int ft_parse_iso8601(const char* s, FILETIME* out);
void ft_to_iso8601(const FILETIME* ft, char* out, int cb);
int ft_cmp(const FILETIME* a, const FILETIME* b);
void ft_now(FILETIME* out);
#endif

/* ---- filesystem ---- */
int ss_file_exists(const wchar_t* path);
int ss_dir_exists(const wchar_t* path);
int ss_ensure_dir(const wchar_t* path);
int ss_copy_file(const wchar_t* src, const wchar_t* dst);
int ss_delete_file(const wchar_t* path);
/* joins with a single separator, writes into out */
wchar_t* ss_path_join(const wchar_t* a, const wchar_t* b, wchar_t* out, int cch);
/* %LOCALAPPDATA%\SaveSync */
void ss_data_dir(wchar_t* out, int cch);
/* %LOCALAPPDATA%\SaveSync\tmp\<leaf> */
void ss_temp_file(const wchar_t* leaf, wchar_t* out, int cch);

/* Runs a command line hidden. Child stdout+stderr go to logfile when given
 * (NULL discards them). Returns 1 when the process ran to completion;
 * *exit_code receives its exit status. */
int ss_run(const wchar_t* cmdline, const wchar_t* logfile, DWORD* exit_code);
/* Appends the tail of a small text file to the log (for child diagnostics). */
void ss_log_file(const wchar_t* path, const char* prefix);

HANDLE ss_engine_acquire(void);
void ss_engine_release(HANDLE lock);

#ifdef __cplusplus
}
#endif

#endif


