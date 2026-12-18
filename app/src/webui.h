/* webui: WebView2 shell for the React UI. One file, no framework beyond WRL. */
#pragma once
#ifndef SS_WEBUI_H
#define SS_WEBUI_H

#ifdef _WIN32
#include <windows.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Opens (or focuses) the WebView2 window serving `webroot`.
 * Returns 1 when the window is up, 0 when WebView2 is unavailable. */
int webui_show(const wchar_t* webroot);
void webui_request_status(void);
void webui_hide(void);
int webui_is_open(void);
void webui_minimize(void);
void webui_maximize(void);
void webui_close(void);
void webui_start_drag(void);
/* 1 selected, 0 cancelled, -1 unavailable/error. */
int webui_pick_path(int folders, wchar_t* out, int cch);

#ifdef __cplusplus
}
#endif

#endif
