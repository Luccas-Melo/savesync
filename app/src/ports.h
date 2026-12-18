#pragma once
#include "manifest.h"
#include "util.h"
int ports_detect(const wchar_t* root,Suggestion* out,int max,int (*is_taken)(const char*));
int ports_detect_ex(const wchar_t* root,Suggestion* out,int max,int (*is_taken)(const char*),int include_incomplete);
void ports_report(SB* out);
int ports_metadata_name(const char* name,const char* exe,char* out,int cb);
