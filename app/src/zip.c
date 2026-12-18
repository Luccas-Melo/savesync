#include "zip.h"
#include "sha256.h"
#include "util.h"

#include <stdlib.h>
#include <string.h>
#include <shellapi.h>
#include <io.h>
#include <fcntl.h>

#include "vendor/miniz.h"

#define MAX_ENTRY_BYTES (512ull * 1024 * 1024)
#define MAX_ARCHIVE_BYTES (2ull * 1024 * 1024 * 1024)

typedef struct {
    mz_zip_archive a;
    int open;
    int ok;
    unsigned count;
    unsigned long long bytes;
} ZipWriter;

static void set_times(const wchar_t* path, const FILETIME* t, int is_dir) {
    HANDLE h;
    if (!t) return;
    h = CreateFileW(path,
                    is_dir ? FILE_WRITE_ATTRIBUTES : (FILE_WRITE_ATTRIBUTES | FILE_READ_ATTRIBUTES),
                    FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                    is_dir ? FILE_FLAG_BACKUP_SEMANTICS : FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    SetFileTime(h, NULL, NULL, t);
    CloseHandle(h);
}

/* ------------------------------------------------------------------ creating */

static int add_file(ZipWriter* w, const wchar_t* full, const char* rel_u8) {
    FILE* f;
    long long size;
    unsigned char* buf;
    mz_bool ok;

    f = _wfopen(full, L"rb");
    if (!f) { LOGE("zip: cannot open %ls", full); return 0; }
    if (_fseeki64(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    size = _ftelli64(f);
    if (_fseeki64(f, 0, SEEK_SET) != 0) { fclose(f); return 0; }
    if (size < 0 || (unsigned long long)size > MAX_ENTRY_BYTES || (unsigned long long)size > MAX_ARCHIVE_BYTES-w->bytes || w->count>=V2_MAX_FILES || strlen(rel_u8)>=256) {
        LOGE("zip: file too large or unreadable: %ls", full);
        fclose(f);
        return 0;
    }

    buf = (unsigned char*)malloc((size_t)size + 1);
    if (!buf) { fclose(f); return 0; }
    if (size > 0 && fread(buf, 1, (size_t)size, f) != (size_t)size) {
        LOGE("zip: short read %ls", full);
        free(buf);
        fclose(f);
        return 0;
    }
    fclose(f);

    ok = mz_zip_writer_add_mem(&w->a, rel_u8, buf, (size_t)size, MZ_BEST_COMPRESSION);
    free(buf);
    if (!ok) { LOGE("zip: add_mem failed (%s) for %s", mz_zip_get_error_string(mz_zip_get_last_error(&w->a)), rel_u8); return 0; }
    w->count++;w->bytes+=(unsigned long long)size;
    return 1;
}

static int walk(ZipWriter* w, const wchar_t* dir, const char* rel_prefix) {
    wchar_t pattern[MAX_PATH * 2];
    WIN32_FIND_DATAW fd;
    HANDLE h;
    int ok = 1;

    ss_path_join(dir, L"*", pattern, MAX_PATH * 2);
    h = FindFirstFileW(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;

    do {
        wchar_t full[MAX_PATH * 2];
        char rel[1024];
        char name_u8[512];

        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) { ok = 0; break; }
        ss_path_join(dir, fd.cFileName, full, MAX_PATH * 2);
        w_to_u8(fd.cFileName, name_u8, sizeof(name_u8));

        if (rel_prefix && rel_prefix[0]) _snprintf_s(rel, sizeof(rel), _TRUNCATE, "%s/%s", rel_prefix, name_u8);
        else _snprintf_s(rel, sizeof(rel), _TRUNCATE, "%s", name_u8);

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            ok = walk(w, full, rel) && ok;
        } else {
            ok = add_file(w, full, rel) && ok;
        }
    } while (FindNextFileW(h, &fd));

    if (GetLastError() != ERROR_NO_MORE_FILES) ok = 0;
    FindClose(h);
    return ok;
}

int zip_create_dir(const wchar_t* srcDir, const wchar_t* zipPath) {
    ZipWriter w;
    FILE* f;
    int ok;

    memset(&w, 0, sizeof(w));
    if (!ss_dir_exists(srcDir)) { LOGE("zip: source dir missing %ls", srcDir); return 0; }
    {   /* create the parent folder of zipPath, never a folder named like it */
        wchar_t parent[MAX_PATH * 2];
        wchar_t* slash;
        wcscpy_s(parent, MAX_PATH * 2, zipPath);
        slash = wcsrchr(parent, L'\\');
        if (slash) { *slash = 0; ss_ensure_dir(parent); }
    }

    f = _wfopen(zipPath, L"wb");
    if (!f) { LOGE("zip: cannot create %ls", zipPath); return 0; }

    memset(&w.a, 0, sizeof(w.a));
    if (!mz_zip_writer_init_cfile(&w.a, f, 0)) {
        LOGE("zip: writer_init failed");
        fclose(f);
        return 0;
    }

    ok = walk(&w, srcDir, "");

    if (!mz_zip_writer_finalize_archive(&w.a)) {
        LOGE("zip: finalize failed");
        ok = 0;
    }
    mz_zip_writer_end(&w.a);
    fclose(f);
    return ok;
}

/* ---------------------------------------------------------------- extracting */

static int entry_name_ok(const char* name) {
    if (!name || !name[0]) return 0;
    if (name[0] == '/' || name[0] == '\\') return 0;
    if (strstr(name, "..") || strchr(name, ':')) return 0;
    {const char* part=name;const char* cursor=name;for(;;cursor++){unsigned char ch=(unsigned char)*cursor;if(ch&&(ch<32||strchr("<>\"|?*",ch)))return 0;if(!ch||ch=='/'||ch=='\\'){size_t n=(size_t)(cursor-part),stem=0;char device[16];if(!n||part[n-1]=='.'||part[n-1]==' ')return 0;while(stem<n&&part[stem]!='.')stem++;if(stem<sizeof(device)){memcpy(device,part,stem);device[stem]=0;if(!_stricmp(device,"CON")||!_stricmp(device,"PRN")||!_stricmp(device,"AUX")||!_stricmp(device,"NUL")||(stem==4&&(!_strnicmp(device,"COM",3)||!_strnicmp(device,"LPT",3))&&device[3]>='1'&&device[3]<='9'))return 0;}if(!ch)break;part=cursor+1;}}}
    return 1;
}


typedef struct {wchar_t path[256];int directory;} SafeZipName;
/* Check the entire directory before creating even the first extracted file. */
static int archive_structure_ok(mz_zip_archive* zip){
 mz_uint n=mz_zip_reader_get_num_files(zip),i;unsigned long long total=0;int ok=1;
 SafeZipName* names;if(n>V2_MAX_FILES)return 0;names=(SafeZipName*)calloc(n?n:1,sizeof(*names));if(!names)return 0;
 for(i=0;ok&&i<n;i++){
  mz_zip_archive_file_stat st;char name[256];size_t k,len;unsigned j,mode;
  if(!mz_zip_reader_file_stat(zip,i,&st)){ok=0;break;}
  len=strlen(st.m_filename);
  if(!len||len>=sizeof(name)||mz_zip_reader_get_filename(zip,i,NULL,0)!=len+1){ok=0;break;}
  memcpy(name,st.m_filename,len+1);names[i].directory=st.m_is_directory!=0;
  if(names[i].directory&&(name[len-1]=='/'||name[len-1]=='\\'))name[--len]=0;
  mode=(st.m_external_attr>>16)&0170000;
  if(!entry_name_ok(name)||(mode&&mode!=0100000&&mode!=0040000)||(st.m_bit_flag&1)||st.m_uncomp_size>MAX_ENTRY_BYTES||st.m_uncomp_size>MAX_ARCHIVE_BYTES-total){ok=0;break;}
  total+=st.m_uncomp_size;
  if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,-1,names[i].path,256)){ok=0;break;}
  for(k=0;names[i].path[k];k++)if(names[i].path[k]==L'\\')names[i].path[k]=L'/';
  {
   const wchar_t* part=names[i].path;const wchar_t* at=part;
   for(;;at++)if(!*at||*at==L'/'){
    size_t length=(size_t)(at-part),stem=0;while(stem<length&&part[stem]!=L'.')stem++;
    if(stem==4&&(!_wcsnicmp(part,L"COM",3)||!_wcsnicmp(part,L"LPT",3))&&(part[3]==0xB9||part[3]==0xB2||part[3]==0xB3))ok=0;
    if(!*at)break;part=at+1;
   }
  }
  for(j=0;j<i;j++){
   size_t a=wcslen(names[i].path),b=wcslen(names[j].path);
   if((a==b&&CompareStringOrdinal(names[i].path,(int)a,names[j].path,(int)b,TRUE)==CSTR_EQUAL)||(!names[j].directory&&a>b&&CompareStringOrdinal(names[i].path,(int)b,names[j].path,(int)b,TRUE)==CSTR_EQUAL&&names[i].path[b]==L'/')||(!names[i].directory&&b>a&&CompareStringOrdinal(names[i].path,(int)a,names[j].path,(int)a,TRUE)==CSTR_EQUAL&&names[j].path[a]==L'/')){ok=0;break;}
  }
 }
 free(names);return ok;
}
static int ordinary_directory_chain(const wchar_t* path){
 wchar_t full[MAX_PATH*2];DWORD n=GetFullPathNameW(path,_countof(full),full,NULL);size_t i;
 if(!n||n>=_countof(full)||!wcsncmp(full,L"\\\\?\\",4)||!wcsncmp(full,L"\\\\.\\",4))return 0;
 for(i=0;i<=n;i++)if(!full[i]||full[i]==L'\\'||full[i]==L'/'){
  wchar_t saved=full[i];DWORD attrs;if(i<3)continue;full[i]=0;attrs=GetFileAttributesW(full);full[i]=saved;
  if(attrs==INVALID_FILE_ATTRIBUTES){DWORD e=GetLastError();if(e!=ERROR_FILE_NOT_FOUND&&e!=ERROR_PATH_NOT_FOUND)return 0;}
  else if((attrs&FILE_ATTRIBUTE_REPARSE_POINT)||!(attrs&FILE_ATTRIBUTE_DIRECTORY))return 0;
 }
 return 1;
}

int zip_extract(const wchar_t* zipPath, const wchar_t* destDir, const FILETIME* force_mtime) {
    mz_zip_archive a;
    FILE* f;
    mz_uint count, i;
    int ok = 1;

    memset(&a, 0, sizeof(a));
    f = _wfopen(zipPath, L"rb");
    if (!f) { LOGE("unzip: cannot open %ls", zipPath); return 0; }

    if (!mz_zip_reader_init_cfile(&a, f, 0, 0)) {
        LOGE("unzip: not a valid zip: %ls", zipPath);
        fclose(f);
        return 0;
    }

    if(!archive_structure_ok(&a)||!ordinary_directory_chain(destDir)){mz_zip_reader_end(&a);fclose(f);return 0;}
    ss_ensure_dir(destDir);

    count = mz_zip_reader_get_num_files(&a);
    for (i = 0; i < count; i++) {
        mz_zip_archive_file_stat st;
        char name_u8[1024];
        char norm[1024];
        wchar_t name_w[1024];
        wchar_t out[MAX_PATH * 2];
        size_t k;

        if (!mz_zip_reader_file_stat(&a, i, &st)) { ok = 0; break; }
        _snprintf_s(name_u8, sizeof(name_u8), _TRUNCATE, "%s", st.m_filename);

        if (st.m_is_directory || name_u8[0] == 0) continue;
        if (!entry_name_ok(name_u8) || st.m_uncomp_size > MAX_ENTRY_BYTES) { LOGE("unzip: refusing entry %s", name_u8); ok = 0; break; }

        /* EmuSync's zips store Windows separators; normalise both ways. */
        for (k = 0; k < sizeof(norm) - 1 && name_u8[k]; k++) norm[k] = (name_u8[k] == '\\') ? '/' : name_u8[k];
        norm[k] = 0;

        if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, norm, -1,
                                 name_w, (int)(sizeof(name_w) / sizeof(name_w[0])))) {
            ok = 0; break;
        }
        for (k = 0; name_w[k]; k++) if (name_w[k] == L'/') name_w[k] = L'\\';
        if (wcslen(destDir) + wcslen(name_w) + 2 >= MAX_PATH * 2) { ok = 0; break; }

        ss_path_join(destDir, name_w, out, MAX_PATH * 2);
        {
            /* make sure the parent chain exists */
            wchar_t parent[MAX_PATH * 2];
            wchar_t* slash;
            wcscpy_s(parent, MAX_PATH * 2, out);
            slash = wcsrchr(parent, L'\\');
            if (slash) { *slash = 0; ss_ensure_dir(parent); }
        }

        {
            void* data = mz_zip_reader_extract_to_heap(&a, i, NULL, 0);
            if (!data) { LOGE("unzip: extract failed for %s", norm); ok = 0; break; }
            {
                FILE* o=NULL;HANDLE target;
                /* Never follow a link or overwrite an existing hardlink. */
                target=CreateFileW(out,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
                if(target!=INVALID_HANDLE_VALUE){int fd=_open_osfhandle((intptr_t)target,_O_BINARY|_O_WRONLY);if(fd>=0){o=_fdopen(fd,"wb");if(!o)_close(fd);}else CloseHandle(target);}
                if (!o) { LOGE("unzip: cannot write %ls", out); mz_free(data); ok = 0; break; }
                if (fwrite(data, 1, (size_t)st.m_uncomp_size, o) != (size_t)st.m_uncomp_size) ok = 0;
                if (fclose(o) != 0) ok = 0;
            }
            mz_free(data);
        }
        if (!ok) break;
        set_times(out, force_mtime, 0);
    }

    mz_zip_reader_end(&a);
    fclose(f);

    /* directories last, so their timestamps are not bumped by file writes */
    if (ok && force_mtime) {
        wchar_t pattern[MAX_PATH * 2];
        WIN32_FIND_DATAW fd;
        HANDLE h;
        ss_path_join(destDir, L"*", pattern, MAX_PATH * 2);
        h = FindFirstFileW(pattern, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                wchar_t full[MAX_PATH * 2];
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
                ss_path_join(destDir, fd.cFileName, full, MAX_PATH * 2);
                set_times(full, force_mtime, 1);
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        set_times(destDir, force_mtime, 1);
    }
    return ok;
}

/* Extract into a fresh sibling directory. Keep the previous directory intact
 * as a recovery copy; never merge obsolete files into the selected revision. */
int zip_replace_dir(const wchar_t* zipPath, const wchar_t* destDir, const FILETIME* mtime) {
    wchar_t dest[MAX_PATH * 2], stage[MAX_PATH * 2], backup[MAX_PATH * 2];
    DWORD n = GetFullPathNameW(destDir, MAX_PATH * 2, dest, NULL);
    DWORD attrs;
    int had_dest;
    if (!n || n >= MAX_PATH * 2 - 90) return 0;
    while (n > 3 && (dest[n-1] == L'\\' || dest[n-1] == L'/')) dest[--n] = 0;
    if (n <= 3 || !destDir[0]) return 0;
    attrs = GetFileAttributesW(dest);
    had_dest = attrs != INVALID_FILE_ATTRIBUTES;
    if (had_dest && (!(attrs & FILE_ATTRIBUTE_DIRECTORY) || (attrs & FILE_ATTRIBUTE_REPARSE_POINT))) return 0;
    _snwprintf_s(stage, MAX_PATH * 2, _TRUNCATE, L"%ls.savesync-stage-%lu-%llu", dest, GetCurrentProcessId(), GetTickCount64());
    _snwprintf_s(backup, MAX_PATH * 2, _TRUNCATE, L"%ls.savesync-backup-%lu-%llu", dest, GetCurrentProcessId(), GetTickCount64());
    if (GetFileAttributesW(stage) != INVALID_FILE_ATTRIBUTES || GetFileAttributesW(backup) != INVALID_FILE_ATTRIBUTES) return 0;
    if (!zip_extract(zipPath, stage, mtime)) { LOGE("restore: staging failed at %ls", stage); return 0; }
    if (had_dest && !MoveFileW(dest, backup)) { LOGE("restore: cannot preserve %ls", dest); return 0; }
    if (!MoveFileW(stage, dest)) {
        if (had_dest && !MoveFileW(backup, dest)) LOGE("restore: rollback failed, recovery copy: %ls", backup);
        return 0;
    }
    if (had_dest) LOGI("restore: previous local directory preserved at %ls", backup);
    return 1;
}

static size_t hash_zip_chunk(void* opaque,mz_uint64 offset,const void* bytes,size_t size){Sha256* hash=(Sha256*)opaque;(void)offset;sha256_update(hash,bytes,size);return size;}
static int preview_file_compare(const void* a,const void* b){return strcmp(((const V2File*)a)->path,((const V2File*)b)->path);}
int zip_manifest(const wchar_t* path,V2Manifest* out){mz_zip_archive zip;FILE* file;unsigned i,n;int ok=1;Sha256 digest;unsigned char binary[32];memset(out,0,sizeof(*out));memset(&zip,0,sizeof(zip));file=_wfopen(path,L"rb");if(!file)return 0;if(!mz_zip_reader_init_cfile(&zip,file,0,0)){fclose(file);return 0;}if(!archive_structure_ok(&zip)){mz_zip_reader_end(&zip);fclose(file);return 0;}n=mz_zip_reader_get_num_files(&zip);out->files=(V2File*)calloc(V2_MAX_FILES,sizeof(V2File));if(!out->files)ok=0;
for(i=0;ok&&i<n;i++){mz_zip_archive_file_stat st;V2File* entry;Sha256 hash;char normalized[256];wchar_t wide[256];size_t k;int j;if(!mz_zip_reader_file_stat(&zip,i,&st)){ok=0;break;}if(st.m_is_directory)continue;if(out->count>=V2_MAX_FILES||strlen(st.m_filename)>=sizeof(normalized)||!entry_name_ok(st.m_filename)||st.m_uncomp_size>MAX_ENTRY_BYTES){ok=0;break;}
for(k=0;st.m_filename[k];k++)normalized[k]=st.m_filename[k]=='\\'?'/':st.m_filename[k];normalized[k]=0;
if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,normalized,-1,wide,_countof(wide))){ok=0;break;}
for(k=0;normalized[k];k++)if((normalized[k]==' '||normalized[k]=='.')&&(!normalized[k+1]||normalized[k+1]=='/'))ok=0;
for(j=0;j<out->count;j++){size_t a=strlen(normalized),b=strlen(out->files[j].path);if(!_stricmp(normalized,out->files[j].path)||(a>b&&!_strnicmp(normalized,out->files[j].path,b)&&normalized[b]=='/')||(b>a&&!_strnicmp(normalized,out->files[j].path,a)&&out->files[j].path[a]=='/'))ok=0;}
if(!ok)break;entry=&out->files[out->count];strcpy_s(entry->path,sizeof(entry->path),normalized);entry->size=(long long)st.m_uncomp_size;sha256_init(&hash);if(!mz_zip_reader_extract_to_callback(&zip,i,hash_zip_chunk,&hash,0)){ok=0;break;}sha256_final(&hash,binary);sha256_hex(binary,entry->hash,sizeof(entry->hash));out->bytes+=entry->size;out->count++;}
mz_zip_reader_end(&zip);fclose(file);if(!ok){v2_free(out);return 0;}qsort(out->files,out->count,sizeof(V2File),preview_file_compare);sha256_init(&digest);for(i=0;i<(unsigned)out->count;i++){char size[32];int nbytes=_snprintf_s(size,sizeof(size),_TRUNCATE,"%lld\n",out->files[i].size);sha256_update(&digest,out->files[i].path,strlen(out->files[i].path)+1);sha256_update(&digest,out->files[i].hash,strlen(out->files[i].hash)+1);sha256_update(&digest,size,nbytes);}sha256_final(&digest,binary);sha256_hex(binary,out->digest,sizeof(out->digest));return 1;}
