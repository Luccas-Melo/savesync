#pragma once
#include "manifest.h"
int emulated_saves(const char*,const char*,const wchar_t*,const wchar_t*,Suggestion*,int*,int,int(*)(const char*),int);
int emulated_shared(const char*,const char*,const wchar_t*,Suggestion*,int,int,int(*)(const char*));
