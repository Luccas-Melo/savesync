#pragma once
#include "sync.h"
#include "util.h"
#define DETECTION_ROOT_MAX 12
typedef struct {int depth,count;wchar_t roots[DETECTION_ROOT_MAX][SS_PATH_MAX];} DetectionSettings;
int detection_load(DetectionSettings* settings);
void detection_json(SB* out);
void detection_update(const char* request,int len,SB* out);
