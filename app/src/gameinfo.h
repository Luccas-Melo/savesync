#pragma once
#include "util.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Fixed Steam store endpoint; no credentials, paths or save data leave the PC. */
void gameinfo_get(unsigned steam_id, SB* out);
void gameinfo_get_game(const char* name, const char* exe, unsigned steam_id, int refresh, SB* out);
#ifdef __cplusplus
}
#endif
