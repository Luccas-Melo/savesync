#pragma once
#include "sync.h"
#include "util.h"
void restore_recoveries(const Config* c,int index,SB* out);
void restore_preview(const Config* c,int index,int revision,const char* recovery,const char* conflict,const wchar_t* external,int local_only,SB* out);
void restore_apply(Config* c,int index,const char* ticket,SB* out);
void restore_discard(const char* ticket);

int recovery_pending(const char* id);
int recovery_hold(const char* id);
int recovery_release(const char* id);

void conflict_compare(const Config* c,int index,SB* out);
