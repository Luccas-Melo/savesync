/* app: shared accessors implemented in main.c */
#pragma once
#ifndef SS_APP_H
#define SS_APP_H

#ifdef _WIN32
#include <windows.h>
#endif

#include "sync.h"

Config* app_config(void);
HICON   app_icon(void);
void    app_manifest_path(wchar_t* out, int cch);
void    app_slug(const char* name, char* out, int cb);
void    app_set_status(const wchar_t* text);
/* tray balloon; harmless when the agent runs headless */
void    app_notify(const wchar_t* title, const wchar_t* msg, int warn);

#endif

void app_request_exit(void);
