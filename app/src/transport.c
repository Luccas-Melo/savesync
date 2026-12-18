#include "transport.h"
#include "progress.h"
#include "gdrive.h"
#include "util.h"

#include <stdlib.h>
#include <string.h>

/* https://rclone.org/docs/#exit-code: 3 = directory absent, 4 = file absent. */
#define RCLONE_NOT_FOUND 3

const wchar_t* transport_rclone_binary(const Config* c) {
    if (c->rclone_path[0]) return c->rclone_path;
    return L"rclone.exe";
}

static const wchar_t* layout_root(const Config* c) {
    if(c->transport==TRANSPORT_GDRIVE)return L"SaveSync_Data/Saves";
    wchar_t root[SS_PATH_MAX],*leaf,*end;const wchar_t* value=c->transport==TRANSPORT_RCLONE?c->rclone_remote:c->remote;size_t n;
    wcscpy_s(root,_countof(root),value);for(n=0;root[n];n++)if(root[n]==L'\\')root[n]=L'/';while(n&&root[n-1]==L'/')root[--n]=0;
    leaf=wcsrchr(root,L'/');if(!leaf)leaf=wcsrchr(root,L':');leaf=leaf?leaf+1:root;
    if(!_wcsicmp(leaf,L"SaveSync_Data"))return L"Saves";
    if(!_wcsicmp(leaf,L"Saves")&&leaf>root){end=leaf-1;*end=0;leaf=wcsrchr(root,L'/');if(!leaf)leaf=wcsrchr(root,L':');leaf=leaf?leaf+1:root;if(!_wcsicmp(leaf,L"SaveSync_Data"))return L"";}
    return L"SaveSync_Data/Saves";
}

/* creates the parent chain of a remote name (may mix / and \) */
static void ensure_parent_dir(const wchar_t* path) {
    wchar_t parent[SS_PATH_MAX];
    size_t i, n;

    wcscpy_s(parent, SS_PATH_MAX, path);
    n = wcslen(parent);
    for (i = n; i > 0; i--) {
        if (parent[i - 1] == L'\\' || parent[i - 1] == L'/') {
            parent[i - 1] = 0;
            if (parent[0]) ss_ensure_dir(parent);
            return;
        }
    }
}

static int safe_local_path(const Config* c, wchar_t* candidate, int cap) {
    wchar_t root[SS_PATH_MAX],full[SS_PATH_MAX],part[SS_PATH_MAX];DWORD a,b;size_t n,i;
    a=GetFullPathNameW(c->remote,_countof(root),root,NULL);b=GetFullPathNameW(candidate,_countof(full),full,NULL);
    if(!a||a>=_countof(root)||!b||b>=_countof(full))return 0;
    n=wcslen(root);while(n>3&&root[n-1]==L'\\')root[--n]=0;
    if(_wcsnicmp(root,full,n)||(root[n-1]!=L'\\'&&full[n]!=L'\\')||wcslen(full)<=n)return 0;
    for(i=n+1;i<=wcslen(full);i++)if(full[i]==L'\\'||!full[i]){DWORD attrs;wcsncpy_s(part,_countof(part),full,i);attrs=GetFileAttributesW(part);if(attrs!=INVALID_FILE_ATTRIBUTES&&(attrs&FILE_ATTRIBUTE_REPARSE_POINT))return 0;}
    return wcscpy_s(candidate,cap,full)==0;
}

static void folder_file(const Config* c, const char* name, wchar_t* out, int cch) {    wchar_t name_w[SS_PATH_MAX];
    u8_to_w(name, name_w, SS_PATH_MAX);
    ss_path_join(c->remote, name_w, out, cch);
}

static void remote_spec(const Config* c, const char* name, wchar_t* out, int cch) {
    wchar_t name_w[SS_PATH_MAX];
    size_t n;
    u8_to_w(name, name_w, SS_PATH_MAX);
    n = wcslen(c->rclone_remote);
    _snwprintf_s(out, (size_t)cch, _TRUNCATE, L"%ls%ls%ls", c->rclone_remote,
                 (n && c->rclone_remote[n - 1] == L'/') ? L"" : L"/", name_w);
}

/* Runs rclone copyto. Returns 1 ok, 0 for "does not exist", -1 on error. */
static int rclone_copyto(const Config* c, const wchar_t* src, const wchar_t* dst) {
    wchar_t cmd[SS_PATH_MAX * 4];
    wchar_t logf[SS_PATH_MAX];
    DWORD code = 0;
    int ran;

    _snwprintf_s(cmd, SS_PATH_MAX * 4, _TRUNCATE, L"\"%ls\" copyto \"%ls\" \"%ls\"",
                 transport_rclone_binary(c), src, dst);

    ss_temp_file(L"rclone.log", logf, SS_PATH_MAX);
    ss_delete_file(logf);

    ran = ss_run(cmd, logf, &code);
    if (!ran) { ss_log_file(logf, "rclone:"); return -1; }

    if (code == 0) return 1;
    if ((code == RCLONE_NOT_FOUND || code == 4)) return 0;

    LOGE("rclone exit %lu for: %ls", code, cmd);
    ss_log_file(logf, "rclone:");
    return -1;
}

static int raw_prepare(const Config* c) {
    if(c->transport==TRANSPORT_GDRIVE)return gdrive_prepare();
    if (c->transport == TRANSPORT_RCLONE) return 1;
    if (!c->remote[0]) return 0;
    { wchar_t saves[SS_PATH_MAX]; if(wcslen(c->remote)+24>=SS_PATH_MAX)return 0; if(!layout_root(c)[0])return ss_ensure_dir(c->remote); ss_path_join(c->remote,layout_root(c),saves,SS_PATH_MAX); return safe_local_path(c,saves,_countof(saves)) && ss_ensure_dir(saves); }
}

static DWORD CALLBACK copy_progress(LARGE_INTEGER total,LARGE_INTEGER done,LARGE_INTEGER stream_total,LARGE_INTEGER stream_done,DWORD stream,DWORD reason,HANDLE src,HANDLE dst,LPVOID data){(void)stream_total;(void)stream_done;(void)stream;(void)reason;(void)src;(void)dst;(void)data;progress_transfer_total(total.QuadPart);progress_transfer_update(done.QuadPart);return PROGRESS_CONTINUE;}
static int observed_copy(const wchar_t* src,const wchar_t* dst){return CopyFileExW(src,dst,copy_progress,NULL,NULL,0)!=0;}
static int archive_name(const char* name){size_t n=strlen(name);return n>=4&&!_stricmp(name+n-4,".zip");}
static int raw_read(const Config* c, const char* name, const wchar_t* local_dst) {
    if(c->transport==TRANSPORT_GDRIVE)return gdrive_read(name,local_dst);
    if (c->transport == TRANSPORT_RCLONE) {
        wchar_t spec[SS_PATH_MAX * 2];
        remote_spec(c, name, spec, SS_PATH_MAX * 2);
        return rclone_copyto(c, spec, local_dst);
    } else {
        wchar_t src[SS_PATH_MAX];
        folder_file(c, name, src, SS_PATH_MAX);
        if (!ss_file_exists(src)) return 0;
        return observed_copy(src, local_dst) ? 1 : -1;
    }
}

static int raw_write(const Config* c, const char* name, const wchar_t* local_src) {
    if(c->transport==TRANSPORT_GDRIVE)return gdrive_write(name,local_src);
    if (c->transport == TRANSPORT_RCLONE) {
        wchar_t spec[SS_PATH_MAX * 2];
        remote_spec(c, name, spec, SS_PATH_MAX * 2);
        return rclone_copyto(c, local_src, spec);
    } else {
        wchar_t dst[SS_PATH_MAX];
        folder_file(c, name, dst, SS_PATH_MAX);
        ensure_parent_dir(dst);
        {
            wchar_t temp[SS_PATH_MAX];
            if (wcslen(dst) + 5 >= SS_PATH_MAX) return -1;
            _snwprintf_s(temp, SS_PATH_MAX, _TRUNCATE, L"%ls.new", dst);
            if (!observed_copy(local_src, temp)) return -1;
            if (!MoveFileExW(temp, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                ss_delete_file(temp); return -1;
            }
            return 1;
        }
    }
}

static int raw_copy_remote(const Config* c, const char* from, const char* to) {
    if(c->transport==TRANSPORT_GDRIVE)return gdrive_copy(from,to);
    if (c->transport == TRANSPORT_RCLONE) {
        wchar_t src[SS_PATH_MAX * 2], dst[SS_PATH_MAX * 2], cmd[SS_PATH_MAX * 5], logf[SS_PATH_MAX];
        DWORD code = 0;
        remote_spec(c, from, src, SS_PATH_MAX * 2);
        remote_spec(c, to, dst, SS_PATH_MAX * 2);
        _snwprintf_s(cmd, SS_PATH_MAX * 5, _TRUNCATE, L"\"%ls\" copyto \"%ls\" \"%ls\"",
                     transport_rclone_binary(c), src, dst);
        ss_temp_file(L"rclone-cp.log", logf, SS_PATH_MAX);
        if (!ss_run(cmd, logf, &code)) return 0;
        if (code == 0) { ss_delete_file(logf); return 1; }
        return 0;
    } else {
        wchar_t src[SS_PATH_MAX], dst[SS_PATH_MAX];
        folder_file(c, from, src, SS_PATH_MAX);
        folder_file(c, to, dst, SS_PATH_MAX);
        ensure_parent_dir(dst);
        return ss_copy_file(src, dst);
    }
}

static int raw_delete(const Config* c, const char* name) {if(c->transport==TRANSPORT_GDRIVE)return gdrive_delete(name);    if (c->transport == TRANSPORT_RCLONE) {
        wchar_t spec[SS_PATH_MAX * 2];
        wchar_t cmd[SS_PATH_MAX * 4];
        wchar_t logf[SS_PATH_MAX];
        DWORD code = 0;

        remote_spec(c, name, spec, SS_PATH_MAX * 2);
        _snwprintf_s(cmd, SS_PATH_MAX * 4, _TRUNCATE, L"\"%ls\" deletefile \"%ls\"",
                     transport_rclone_binary(c), spec);
        ss_temp_file(L"rclone-del.log", logf, SS_PATH_MAX);
        if (!ss_run(cmd, logf, &code)) return 0;
        if (code == 0 || (code == RCLONE_NOT_FOUND || code == 4)) { ss_delete_file(logf); return 1; }
        return 0;
    } else {
        wchar_t path[SS_PATH_MAX];
        folder_file(c, name, path, SS_PATH_MAX);
        return ss_delete_file(path);
    }
}

int transport_probe(const Config* c, wchar_t* message, int cch) {if(c->transport==TRANSPORT_GDRIVE)return gdrive_probe(message,cch);    if (c->transport == TRANSPORT_RCLONE) {
        wchar_t cmd[SS_PATH_MAX * 3];
        wchar_t logf[SS_PATH_MAX];
        DWORD code = 0;

        if (!c->rclone_remote[0]) {
            _snwprintf_s(message, (size_t)cch, _TRUNCATE, L"remote do rclone nao configurado");
            return 0;
        }
        _snwprintf_s(cmd, SS_PATH_MAX * 3, _TRUNCATE, L"\"%ls\" lsd \"%ls\"",
                     transport_rclone_binary(c), c->rclone_remote);
        ss_temp_file(L"rclone-probe.log", logf, SS_PATH_MAX);
        if (!ss_run(cmd, logf, &code)) {
            _snwprintf_s(message, (size_t)cch, _TRUNCATE, L"nao consegui executar %ls",
                         transport_rclone_binary(c));
            return 0;
        }
        if (code != 0) {
            char tail[600] = { 0 };
            FILE* f = _wfopen(logf, L"rb");
            if (f) { fread(tail, 1, sizeof(tail) - 1, f); fclose(f); }
            {
                wchar_t tail_w[600];
                u8_to_w(tail, tail_w, 600);
                _snwprintf_s(message, (size_t)cch, _TRUNCATE, L"rclone saiu com %lu: %ls", code, tail_w);
            }
            return 0;
        }
        ss_delete_file(logf);
        _snwprintf_s(message, (size_t)cch, _TRUNCATE, L"rclone OK (%ls)", c->rclone_remote);
        return 1;
    }

    if (!raw_prepare(c)) {
        _snwprintf_s(message, (size_t)cch, _TRUNCATE, L"pasta remota inacessivel: %ls", c->remote);
        return 0;
    }
    _snwprintf_s(message, (size_t)cch, _TRUNCATE, L"pasta OK (%ls)", c->remote);
    return 1;
}

/* Logical legacy names stay inside the engine; all new objects live in this layout. */
static int organized_name(const Config* c, const char* name, char* out, int cb) {
    char id[128]; size_t len = strlen(name); const char* suffix = NULL;
    if (strstr(name, "..") || strchr(name, '\\') || strchr(name, ':') || name[0] == '/') return 0;
    if (!strcmp(name, "game-list.json")) _snprintf_s(out, cb, _TRUNCATE, "SaveSync_Data/Saves/index.json");
    else if (!strncmp(name, "v2/", 3)) _snprintf_s(out, cb, _TRUNCATE, "SaveSync_Data/Saves/backup/%s", name+3);
    else if (!strncmp(name, "game-", 5)) {
        if (len > 19 && !strcmp(name+len-14, "-metadata.json")) suffix = "metadata.json";
        else if (len > 9 && !strcmp(name+len-4, ".zip")) suffix = "save.zip";
        else return 0;
        { size_t count = len - 5 - (!strcmp(suffix, "metadata.json") ? 14 : 4); if (!count || count >= sizeof(id)) return 0; memcpy(id,name+5,count);id[count]=0; if(strchr(id,'/'))return 0; }
        if (!_stricmp(id, "backup")) return 0; /* reserved directory */
        _snprintf_s(out, cb, _TRUNCATE, "SaveSync_Data/Saves/%s/%s", id, suffix);
    } else return 0;
    {char prefix[64],leaf[SS_PATH_MAX];w_to_u8(layout_root(c),prefix,sizeof(prefix));strcpy_s(leaf,sizeof(leaf),out+20);_snprintf_s(out,cb,_TRUNCATE,"%s%s%s",prefix,prefix[0]?"/":"",leaf);}
    return strlen(out)+1 < (size_t)cb;
}
int transport_read(const Config* c, const char* name, const wchar_t* dst) {
    char mapped[SS_PATH_MAX]; int rc;
    if (!organized_name(c,name,mapped,sizeof(mapped))) return -1;
    if(archive_name(name)&&c->transport!=TRANSPORT_RCLONE)progress_transfer_begin("download",0);
    rc=raw_read(c,mapped,dst);
    if(archive_name(name))progress_transfer_end();
    if(rc==0&&c->transport!=TRANSPORT_GDRIVE){if(archive_name(name)&&c->transport!=TRANSPORT_RCLONE)progress_transfer_begin("download",0);rc=raw_read(c,name,dst);if(archive_name(name))progress_transfer_end();}return rc;
}
int transport_write(const Config* c,const char* name,const wchar_t* src) {char mapped[SS_PATH_MAX];int rc;if(!organized_name(c,name,mapped,sizeof(mapped)))return -1;if(archive_name(name)&&c->transport!=TRANSPORT_RCLONE){WIN32_FILE_ATTRIBUTE_DATA info;long long size=0;if(GetFileAttributesExW(src,GetFileExInfoStandard,&info))size=((long long)info.nFileSizeHigh<<32)|info.nFileSizeLow;progress_transfer_begin("upload",size);}rc=raw_write(c,mapped,src);if(archive_name(name))progress_transfer_end();return rc;}
int transport_copy_remote(const Config* c,const char* from,const char* to) {char src[SS_PATH_MAX],dst[SS_PATH_MAX];return organized_name(c,from,src,sizeof(src))&&organized_name(c,to,dst,sizeof(dst))?raw_copy_remote(c,src,dst):0;}
int transport_delete(const Config* c,const char* name) { char mapped[SS_PATH_MAX]; return organized_name(c,name,mapped,sizeof(mapped)) ? raw_delete(c,mapped) : 0; }
static int move_local_object(const Config* c,const char* logical) {
    wchar_t src[SS_PATH_MAX],dst[SS_PATH_MAX];char mapped[SS_PATH_MAX];DWORD attrs;
    if(!organized_name(c,logical,mapped,sizeof(mapped))) return 0;
    if(wcslen(c->remote)+strlen(mapped)+2>=SS_PATH_MAX)return 0;
    folder_file(c,logical,src,SS_PATH_MAX);folder_file(c,mapped,dst,SS_PATH_MAX);
    if(!safe_local_path(c,src,_countof(src))||!safe_local_path(c,dst,_countof(dst)))return 0;
    attrs=GetFileAttributesW(src);if(attrs==INVALID_FILE_ATTRIBUTES)return GetLastError()==ERROR_FILE_NOT_FOUND||GetLastError()==ERROR_PATH_NOT_FOUND;
    if(attrs&FILE_ATTRIBUTE_REPARSE_POINT){LOGE("layout: refusing reparse source %ls",src);return 0;}
    if(GetFileAttributesW(dst)!=INVALID_FILE_ATTRIBUTES){LOGE("layout: destination already exists, no overwrite: %ls",dst);return 0;}
    ensure_parent_dir(dst);if(!MoveFileW(src,dst)){LOGE("layout: cannot move %ls to %ls (%lu)",src,dst,GetLastError());return 0;}return 1;
}
static int migrate_folder(const Config* c) {
    wchar_t pattern[SS_PATH_MAX],old[SS_PATH_MAX];WIN32_FIND_DATAW fd;HANDLE search;int ok=1;
    const wchar_t* masks[]={L"game-*.zip",L"game-*-metadata.json",L"game-list.json"};int i;
    for(i=0;i<3;i++){
        ss_path_join(c->remote,masks[i],pattern,SS_PATH_MAX);search=FindFirstFileW(pattern,&fd);
        if(search==INVALID_HANDLE_VALUE) { DWORD e=GetLastError();if(e!=ERROR_FILE_NOT_FOUND&&e!=ERROR_PATH_NOT_FOUND)return 0;continue; }
        do {char name[SS_PATH_MAX];if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;w_to_u8(fd.cFileName,name,sizeof(name));if(!move_local_object(c,name)){ok=0;break;}}while(FindNextFileW(search,&fd));FindClose(search);if(!ok)return 0;
    }
    ss_path_join(c->remote,L"v2",old,SS_PATH_MAX);
    if(GetFileAttributesW(old)==INVALID_FILE_ATTRIBUTES)return 1;
    if(GetFileAttributesW(old)&FILE_ATTRIBUTE_REPARSE_POINT)return 0;
    ss_path_join(old,L"*",pattern,SS_PATH_MAX);search=FindFirstFileW(pattern,&fd);
    if(search==INVALID_HANDLE_VALUE)return 0;
    do {char part[SS_PATH_MAX],logical[SS_PATH_MAX];if(!wcscmp(fd.cFileName,L".")||!wcscmp(fd.cFileName,L".."))continue;w_to_u8(fd.cFileName,part,sizeof(part));_snprintf_s(logical,sizeof(logical),_TRUNCATE,"v2/%s",part);if(!move_local_object(c,logical)){ok=0;break;}}while(FindNextFileW(search,&fd));FindClose(search);
    if(ok)RemoveDirectoryW(old);return ok;
}
static int migrate_rclone(const Config* c) {
    wchar_t cmd[SS_PATH_MAX*6],listing[SS_PATH_MAX],log[SS_PATH_MAX];DWORD code;FILE* file;char line[SS_PATH_MAX];int ok=1;
    ss_temp_file(L"layout-list.txt",listing,SS_PATH_MAX);ss_temp_file(L"layout-move.log",log,SS_PATH_MAX);
    _snwprintf_s(cmd,_countof(cmd),_TRUNCATE,L"\"%ls\" lsf \"%ls\" --recursive --files-only --include \"/game-*.zip\" --include \"/game-*-metadata.json\" --include \"/game-list.json\" --include \"/v2/**\"",transport_rclone_binary(c),c->rclone_remote);
    if(!ss_run(cmd,listing,&code))return 0;if(code==3||code==4){ss_delete_file(listing);return 1;}if(code)return 0;
    file=_wfopen(listing,L"rb");if(!file)return 0;
    while(fgets(line,sizeof(line),file)){
        char mapped[SS_PATH_MAX];wchar_t src[SS_PATH_MAX*2],dst[SS_PATH_MAX*2];line[strcspn(line,"\r\n")]=0;if(!line[0])continue;
        if(!organized_name(c,line,mapped,sizeof(mapped))){ok=0;break;}
        remote_spec(c,line,src,_countof(src));remote_spec(c,mapped,dst,_countof(dst));
        _snwprintf_s(cmd,_countof(cmd),_TRUNCATE,L"\"%ls\" moveto \"%ls\" \"%ls\" --immutable --checksum",transport_rclone_binary(c),src,dst);
        if(!ss_run(cmd,log,&code)||code){LOGE("layout: rclone move failed; source remains recoverable");ok=0;break;}
    }
    fclose(file);ss_delete_file(listing);
    if(ok){wchar_t old[SS_PATH_MAX*2];remote_spec(c,"v2",old,_countof(old));_snwprintf_s(cmd,_countof(cmd),_TRUNCATE,L"\"%ls\" rmdirs \"%ls\"",transport_rclone_binary(c),old);if(!ss_run(cmd,log,&code)||(code&&code!=3&&code!=4))LOGW("layout: empty legacy directories could not be removed");}
    ss_delete_file(log);return ok;
}
int transport_prepare(const Config* c) {
    if(c->transport==TRANSPORT_GDRIVE)return gdrive_prepare();
    static wchar_t prepared[SS_PATH_MAX];static int kind=-1;const wchar_t* root=c->transport==TRANSPORT_RCLONE?c->rclone_remote:c->remote;
    if(!raw_prepare(c))return 0;
    if(kind==c->transport&&!wcscmp(prepared,root))return 1;
    if(!(c->transport==TRANSPORT_RCLONE?migrate_rclone(c):migrate_folder(c)))return 0;
    wcscpy_s(prepared,_countof(prepared),root);kind=c->transport;return 1;
}

int transport_mirror(const Config* c,const char* from,const char* to,const wchar_t* local_src){char a[SS_PATH_MAX],b[SS_PATH_MAX];if(c->transport!=TRANSPORT_GDRIVE)return transport_write(c,to,local_src);return organized_name(c,from,a,sizeof(a))&&organized_name(c,to,b,sizeof(b))&&gdrive_mirror(a,b);}
int transport_repair_mirror(const Config* c,const char* id){char from[300],to[128],a[SS_PATH_MAX],b[SS_PATH_MAX];if(c->transport!=TRANSPORT_GDRIVE)return 1;_snprintf_s(from,sizeof(from),_TRUNCATE,"v2/%s/save.zip",id);_snprintf_s(to,sizeof(to),_TRUNCATE,"game-%s.zip",id);return organized_name(c,from,a,sizeof(a))&&organized_name(c,to,b,sizeof(b))&&gdrive_repair_mirror(a,b);}
