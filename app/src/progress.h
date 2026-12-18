#pragma once
#include "util.h"
#ifdef __cplusplus
extern "C" {
#endif
void progress_begin(const char* id,const char* name,const char* kind);
void progress_stage(const char* stage);
void progress_end(int result);
void progress_transfer_begin(const char* direction,long long total);
void progress_transfer_total(long long total);
void progress_transfer_update(long long done);
void progress_transfer_resume(long long done);
void progress_transfer_restart(void);
void progress_transfer_end(void);
void progress_retry(int waiting,unsigned milliseconds);
void progress_json(SB* out);
#ifdef __cplusplus
}
#endif
