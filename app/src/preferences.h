#pragma once
#include "util.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { int notify_errors,notify_success,start_minimized,close_exits,metadata_online,history_keep,history_days,history_mib,motion,sounds_enabled,sound_volume; long long pause_until; } Preferences;
void preferences_load(void);
Preferences preferences_get(void);
int preferences_paused(void);
void preferences_json(SB* out);
void preferences_update(const char* request,int len,SB* out);

#ifdef __cplusplus
}
#endif
