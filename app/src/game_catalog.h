#pragma once
#include "sync.h"
#include "util.h"
#ifdef __cplusplus
extern "C" {
#endif
int catalog_title_id(const wchar_t* id,char* name,int cap);
void catalog_display_name(const char* name,char* display,int cap);
int catalog_game_info(const Game* game,SB* out);
int catalog_game_icon(const Game* game,SB* out);
int catalog_is_emulated_game(const Game* game);
#ifdef __cplusplus
}
#endif
