#pragma once
#include "manifest.h"
#include "util.h"
#define PORT_PROFILE_MAX 16
typedef struct {char id[64],name[128],exe[96],hash[65];wchar_t root[SS_PATH_MAX],save[SS_PATH_MAX];int relative;} PortProfile;
typedef struct {int count;PortProfile items[PORT_PROFILE_MAX];} PortProfiles;
int port_profiles_load(PortProfiles* profiles);
void port_profiles_json(SB* out);
void port_profiles_update(const char* request,int len,SB* out);
int port_profiles_at(const PortProfiles* profiles,const wchar_t* root,Suggestion* out,int count,int max,int (*taken)(const char*),int incomplete);
