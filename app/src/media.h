#pragma once
#include "sync.h"
#include "util.h"
#ifdef __cplusplus
extern "C" {
#endif
void media_remember_executable(const Game* game,const char* selected,const char* installation);
void media_game_icon(const Game* game,SB* out);
int media_sound(const char* kind);
#ifdef __cplusplus
}
#endif
