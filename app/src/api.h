/* api: local command API. Same dispatcher serves the named pipe (external
 * clients: CLI, Decky plugin, automation) and the WebView2 bridge (the UI). */
#pragma once
#ifndef SS_API_H
#define SS_API_H

#include "util.h"
#include "sync.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Creates the token file when missing and returns it. */
void api_token(char* out, int cb);

/* Handles one request (a JSON object) and appends the JSON reply to `out`.
 * Never fails: errors come back as {"ok":false,"error":"..."}. */
void api_dispatch(const char* request, int len, SB* out);

/* Starts the named-pipe server on a background thread (idempotent). */
/* Publishes only successfully persisted configuration for immediate UI reads. */
void api_publish_config(const Config* config);
void api_start(void);
void api_stop(void);

#ifdef __cplusplus
}
#endif

#endif
