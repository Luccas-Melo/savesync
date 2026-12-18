#pragma once
#include "util.h"
#ifdef __cplusplus
extern "C" {
#endif
/* No secrets are returned by this API. OAuth uses the system browser. */
void gdrive_status(SB* out);
void gdrive_connect(SB* out);
void gdrive_cancel(SB* out);
void gdrive_disconnect(SB* out);
void gdrive_import(const wchar_t* file,SB* out);
int gdrive_ready(void);
int gdrive_prepare(void);
int gdrive_probe(wchar_t* message,int cch);
int gdrive_read(const char* path,const wchar_t* destination);
int gdrive_write(const char* path,const wchar_t* source);
int gdrive_copy(const char* from,const char* to);
int gdrive_delete(const char* path);
int gdrive_mirror(const char* from,const char* to);
int gdrive_repair_mirror(const char* from,const char* to);
int gdrive_cli(int argc,wchar_t** argv);
#ifdef __cplusplus
}
#endif
