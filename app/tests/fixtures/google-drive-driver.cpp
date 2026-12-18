#define UNICODE
#define _UNICODE
#include <windows.h>
#include <stdio.h>
#include <string>
#include "gdrive.h"
#include "progress.h"
extern "C" {
#include "json.h"
}
// This transport-only fixture does not load the presentation catalog. The engine fixture links the real catalog.
extern "C" void catalog_display_name(const char* name,char* display,int cap){if(cap>0)strncpy_s(display,(size_t)cap,name?name:"",_TRUNCATE); }
int main(){char line[16384];while(fgets(line,sizeof(line),stdin)){Json j;SB out;sb_init(&out);if(json_parse(&j,line,(int)strlen(line))<=0)return 2;int root=json_root(&j);char cmd[32]={0},path[2048]={0},to[2048]={0},local[4096]={0};wchar_t file[2048];json_str(&j,json_get(&j,root,"cmd"),cmd,sizeof(cmd));json_str(&j,json_get(&j,root,"path"),path,sizeof(path));json_str(&j,json_get(&j,root,"to"),to,sizeof(to));json_str(&j,json_get(&j,root,"local"),local,sizeof(local));u8_to_w(local,file,2048);int rc=0;if(!strcmp(cmd,"status"))gdrive_status(&out);else if(!strcmp(cmd,"connect"))gdrive_connect(&out);else if(!strcmp(cmd,"cancel"))gdrive_cancel(&out);else if(!strcmp(cmd,"disconnect"))gdrive_disconnect(&out);else if(!strcmp(cmd,"import"))gdrive_import(file,&out);else if(!strcmp(cmd,"prepare")){rc=gdrive_prepare();sb_printf(&out,"{\"result\":%d}",rc);}else if(!strcmp(cmd,"progress"))progress_json(&out);else if(!strcmp(cmd,"write")){WIN32_FILE_ATTRIBUTE_DATA size;long long total=GetFileAttributesExW(file,GetFileExInfoStandard,&size)?((long long)size.nFileSizeHigh<<32)|size.nFileSizeLow:0;progress_begin("driver","Upload de teste","sync");progress_transfer_begin("upload",total);rc=gdrive_write(path,file);progress_end(rc==1?1:0);sb_printf(&out,"{\"result\":%d}",rc);}else if(!strcmp(cmd,"read")){progress_begin("driver","Download de teste","sync");progress_transfer_begin("download",0);rc=gdrive_read(path,file);progress_end(rc==1?2:0);sb_printf(&out,"{\"result\":%d}",rc);}else if(!strcmp(cmd,"copy")){rc=gdrive_copy(path,to);sb_printf(&out,"{\"result\":%d}",rc);}else if(!strcmp(cmd,"mirror")){rc=gdrive_mirror(path,to);sb_printf(&out,"{\"result\":%d}",rc);}else if(!strcmp(cmd,"repair-mirror")){rc=gdrive_repair_mirror(path,to);sb_printf(&out,"{\"result\":%d}",rc);}else if(!strcmp(cmd,"delete")){rc=gdrive_delete(path);sb_printf(&out,"{\"result\":%d}",rc);}else if(!strcmp(cmd,"probe")){wchar_t message[600];rc=gdrive_probe(message,600);char text[2400];w_to_u8(message,text,sizeof(text));sb_printf(&out,"{\"result\":%d,\"message\":",rc);sb_putc(&out,'"');sb_puts_json(&out,text);sb_puts(&out,"\"}");}if(out.buf)puts(out.buf);fflush(stdout);sb_free(&out);json_free(&j);}return 0;}

