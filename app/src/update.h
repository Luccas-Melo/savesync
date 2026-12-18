/* update: signed-by-TLS self-update against GitHub Releases.
   The agent downloads the release zip, verifies SHA256SUMS.txt and swaps the
   running installation through a small helper that restarts SaveSync. */
#pragma once
#ifndef SS_UPDATE_H
#define SS_UPDATE_H

#include <windows.h>
#include "util.h"
#include "sync.h"

#define SS_UPDATE_REPO   L"Luccas-Melo/savesync"
#define SS_UPDATE_API    L"https://api.github.com/repos/Luccas-Melo/savesync/releases/latest"
#define SS_UPDATE_TIMEOUT_MS 8000

typedef struct {
    int state;              /* 0 idle, 1 checking, 2 downloading, 3 ready, 4 error */
    double progress;        /* 0..1 while downloading */
    wchar_t latest[64];     /* tag of the newest release, e.g. v0.1.0 */
    wchar_t date[64];       /* published_at, display ready */
    wchar_t url[2048];      /* browser_download_url of the zip asset */
    wchar_t path[SS_PATH_MAX];
    wchar_t error[512];
} UpdateInfo;

void    update_init(void);
int     update_check(const wchar_t* current, UpdateInfo* out);   /* sync, 0 = ok */
int     update_start_download(UpdateInfo* info);                 /* background, 0 = started */
int     update_status(UpdateInfo* out);
int     update_install(const wchar_t* zip, const wchar_t* appdir); /* 0 = helper launched */
int     update_prepare(const UpdateInfo* info);                   /* store latest + url for start */
int     update_install_current(const wchar_t* appdir);            /* download-ready -> install */
int     update_last_error(wchar_t* out, int cch);
int     update_parse_release(const char* json, UpdateInfo* out);
int     update_is_newer(const wchar_t* current, const wchar_t* latest);

#endif