#include "v2.h"
#include "util.h"
#include "json.h"
#include "sha256.h"
#include "transport.h"
#include "preferences.h"
#include "api_request.h"
#include "zip.h"
#include "events.h"
#include <bcrypt.h>
#include <limits.h>
#pragma comment(lib,"bcrypt.lib")
#include <time.h>

#include <stdlib.h>
#include <string.h>


typedef struct {V2Head head;V2HistEntry entries[V2_MAX_HISTORY];int pending[V2_MAX_HISTORY],count;char fingerprint[65];} HistorySnapshot;
typedef struct {int remove[V2_MAX_HISTORY],reason[V2_MAX_HISTORY],count;long long bytes,total;} CleanupPlan;
static int history_load(const Config*,const char*,HistorySnapshot*);
static int history_store(const Config*,const char*,const HistorySnapshot*);
static void cleanup_plan(const HistorySnapshot*,const Preferences*,CleanupPlan*);
static int cleanup_execute(const Config*,const char*,const HistorySnapshot*,const CleanupPlan*,int*,int*,int*);

/* --------------------------------------------------------------- utilities */

static int remote_read_all(const Config* c, const char* name, char** out, int* len) {
    wchar_t tmp[SS_PATH_MAX];
    int rc;
    *out = NULL;
    if (len) *len = 0;
    {unsigned char random[16];char hex[33];wchar_t leaf[100];int i;if(BCryptGenRandom(NULL,random,sizeof(random),BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0)return -1;for(i=0;i<16;i++)sprintf_s(hex+i*2,3,"%02x",random[i]);_snwprintf_s(leaf,100,_TRUNCATE,L"v2read-%lu-%hs.tmp",GetCurrentProcessId(),hex);ss_temp_file(leaf,tmp,SS_PATH_MAX);if(GetFileAttributesW(tmp)!=INVALID_FILE_ATTRIBUTES)return -1;}
    rc = transport_read(c, name, tmp);
    if (rc <= 0) { ss_delete_file(tmp); return rc; }
    {DWORD attrs=GetFileAttributesW(tmp);if(attrs!=INVALID_FILE_ATTRIBUTES&&!(attrs&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&(attrs&FILE_ATTRIBUTE_READONLY))SetFileAttributesW(tmp,(attrs&~FILE_ATTRIBUTE_READONLY)?attrs&~FILE_ATTRIBUTE_READONLY:FILE_ATTRIBUTE_NORMAL);}
    {
        FILE* f = _wfopen(tmp, L"rb");
        long n;
        char* buf;
        if (!f) { ss_delete_file(tmp); return -1; }
        fseek(f, 0, SEEK_END);
        n = ftell(f);
        if (n < 0 || n > 8*1024*1024) { fclose(f); ss_delete_file(tmp); return -1; }
        rewind(f);
        buf = (char*)malloc((size_t)n + 1);
        if (buf && (n == 0 || fread(buf, 1, (size_t)n, f) == (size_t)n)) {
            buf[n] = 0;
            *out = buf;
            if (len) *len = (int)n;
        } else {
            free(buf);
        }
        fclose(f);
    }
    ss_delete_file(tmp);
    return *out ? 1 : -1;
}

static int remote_write_all(const Config* c, const char* name, const char* data, int len) {
    wchar_t tmp[SS_PATH_MAX];
    int rc;
    FILE* f;

    ss_temp_file(L"v2write.tmp", tmp, SS_PATH_MAX);
    f = _wfopen(tmp, L"wb");
    if (!f) return 0;
    rc = len == 0 || fwrite(data, 1, (size_t)len, f) == (size_t)len;
    if (fclose(f) != 0) rc = 0;
    if (!rc) { ss_delete_file(tmp); return 0; }
    rc = transport_write(c, name, tmp);
    ss_delete_file(tmp);
    return rc == 1;
}

static void v2_path(const char* game_id, const char* leaf, char* out, int cb) {
    _snprintf_s(out, (size_t)cb, _TRUNCATE, "v2/%s/%s", game_id, leaf);
}

static void v2_hist_path(const char* game_id, const char* leaf, char* out, int cb) {
    _snprintf_s(out, (size_t)cb, _TRUNCATE, "v2/%s/history/%s", game_id, leaf);
}

static int cmp_file(const void* a, const void* b) {
    return strcmp(((const V2File*)a)->path, ((const V2File*)b)->path);
}

/* --------------------------------------------------------------- scanning */

static int manifest_add(V2Manifest* m, const char* rel, const wchar_t* full, long long size) {
    V2File* f;
    if (m->count >= V2_MAX_FILES) { m->overflow = 1; return 0; }
    if (m->count >= m->cap) {
        int ncap = m->cap ? m->cap * 2 : 128;
        V2File* nf = (V2File*)realloc(m->files, (size_t)ncap * sizeof(V2File));
        if (!nf) return 0;
        m->files = nf;
        m->cap = ncap;
    }
    f = &m->files[m->count];
    if (strlen(rel) >= sizeof(f->path)) return 0;
    _snprintf_s(f->path, sizeof(f->path), _TRUNCATE, "%s", rel);
    if (!sha256_file(full, f->hash, sizeof(f->hash))) return 0;
    f->size = size;
    m->bytes += size;
    m->count++;
    return 1;
}

static int scan_walk(V2Manifest* m, const wchar_t* dir, const char* prefix) {
    wchar_t pattern[SS_PATH_MAX];
    WIN32_FIND_DATAW fd;
    HANDLE h;
    int ok = 1;

    ss_path_join(dir, L"*", pattern, SS_PATH_MAX);
    h = FindFirstFileW(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;

    do {
        wchar_t full[SS_PATH_MAX];
        char name_u8[512];
        char rel[600];

        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;

        ss_path_join(dir, fd.cFileName, full, SS_PATH_MAX);
        w_to_u8(fd.cFileName, name_u8, sizeof(name_u8));

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (prefix[0]) _snprintf_s(rel, sizeof(rel), _TRUNCATE, "%s/%s", prefix, name_u8);
            else _snprintf_s(rel, sizeof(rel), _TRUNCATE, "%s", name_u8);
            if (strlen(prefix) + strlen(name_u8) + 2 >= sizeof(rel)) ok = 0;
            else ok = scan_walk(m, full, rel) && ok;
        } else {
            long long size = ((long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            if (prefix[0]) _snprintf_s(rel, sizeof(rel), _TRUNCATE, "%s/%s", prefix, name_u8);
            else _snprintf_s(rel, sizeof(rel), _TRUNCATE, "%s", name_u8);
            if (strlen(prefix) + strlen(name_u8) + 2 >= sizeof(rel)) ok = 0;
            else ok = manifest_add(m, rel, full, size) && ok;
        }
    } while (FindNextFileW(h, &fd));

    if (GetLastError() != ERROR_NO_MORE_FILES) ok = 0;
    FindClose(h);
    return ok;
}

int v2_scan(const wchar_t* dir, V2Manifest* m) {
    Sha256 c;
    unsigned char digest[32];
    int i;

    memset(m, 0, sizeof(*m));
    if (!ss_dir_exists(dir)) return 0;

    if (!scan_walk(m, dir, "") || m->overflow) { v2_free(m); return 0; }
    qsort(m->files, (size_t)m->count, sizeof(V2File), cmp_file);

    /* digest over "path\0hash\0size\n" in sorted order */
    sha256_init(&c);
    for (i = 0; i < m->count; i++) {
        char size_text[32];
        int n = _snprintf_s(size_text, sizeof(size_text), _TRUNCATE, "%lld\n", m->files[i].size);
        sha256_update(&c, m->files[i].path, strlen(m->files[i].path) + 1);
        sha256_update(&c, m->files[i].hash, strlen(m->files[i].hash) + 1);
        sha256_update(&c, size_text, (size_t)n);
    }
    sha256_final(&c, digest);
    sha256_hex(digest, m->digest, sizeof(m->digest));
    return 1;
}

void v2_free(V2Manifest* m) {
    free(m->files);
    memset(m, 0, sizeof(*m));
}

/* ------------------------------------------------------------ local state */

static void state_path(const char* game_id, wchar_t* out, int cch) {
    wchar_t base[SS_PATH_MAX];
    wchar_t dir[SS_PATH_MAX];
    wchar_t leaf[128];
    ss_data_dir(base, SS_PATH_MAX);
    ss_path_join(base, L"state", dir, SS_PATH_MAX);
    ss_ensure_dir(dir);
    u8_to_w(game_id, leaf, 128);
    ss_path_join(dir, leaf, out, cch);
}

int v2_state_read(const char* game_id, int* base_rev, char* hash, int cb) {
    wchar_t path[SS_PATH_MAX];
    FILE* f;
    char buf[1024];
    size_t n;
    Json j;

    *base_rev = 0;
    if (cb > 0) hash[0] = 0;

    state_path(game_id, path, SS_PATH_MAX);
    f = _wfopen(path, L"rb");
    if (!f) return 0;
    n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;

    if (json_parse(&j, buf, (int)n) > 0) {
        int root = json_root(&j);
        *base_rev = (int)json_int(&j, json_get(&j, root, "base_revision"), 0);
        json_str(&j, json_get(&j, root, "local_hash"), hash, cb);
        json_free(&j);
        return 1;
    }
    return 0;
}

int v2_state_write(const char* game_id, int base_rev, const char* hash) {
    wchar_t path[SS_PATH_MAX];
    FILE* f;

    state_path(game_id, path, SS_PATH_MAX);
    f = _wfopen(path, L"wb");
    if (!f) return 0;
    fprintf(f, "{\"game_id\":\"%s\",\"base_revision\":%d,\"local_hash\":\"%s\"}\n",
            game_id, base_rev, hash);
    fclose(f);
    return 1;
}

/* --------------------------------------------------------------- cloud v2 */

int v2_head_read(const Config* c, const char* game_id, V2Head* out) {
    char name[300];
    char* text;
    Json j;
    int root, rc;

    memset(out, 0, sizeof(*out));
    v2_path(game_id, "head.json", name, sizeof(name));
    rc = remote_read_all(c, name, &text, NULL);
    if (rc <= 0) return rc;

    if (json_parse(&j, text, (int)strlen(text)) > 0) {
        root = json_root(&j);
        out->exists = 1;
        out->revision = (int)json_int(&j, json_get(&j, root, "revision"), 0);
        out->parent = (int)json_int(&j, json_get(&j, root, "parent"), 0);
        out->files = (int)json_int(&j, json_get(&j, root, "files"), 0);
        out->bytes = json_int(&j, json_get(&j, root, "bytes"), 0);
        json_str(&j, json_get(&j, root, "device"), out->device, sizeof(out->device));
        json_str(&j, json_get(&j, root, "written_at"), out->written_at, sizeof(out->written_at));
        json_free(&j);
    }
    free(text);
    return out->exists && out->revision > 0 ? 1 : -1;
}

int v2_head_write(const Config* c, const char* game_id, const V2Head* h) {
    SB sb;
    char name[300];
    int ok;

    sb_init(&sb);
    sb_printf(&sb,
              "{\"game_id\":\"%s\",\"revision\":%d,\"parent\":%d,\"device\":\"%s\","
              "\"written_at\":\"%s\",\"files\":%d,\"bytes\":%lld}\n",
              game_id, h->revision, h->parent, h->device, h->written_at, h->files, h->bytes);

    v2_path(game_id, "head.json", name, sizeof(name));
    ok = remote_write_all(c, name, sb.buf, (int)sb.len);
    sb_free(&sb);
    return ok;
}

int v2_manifest_write(const Config* c, const char* game_id, const V2Manifest* m, int revision) {
    SB sb;
    char name[300];
    int i, ok;

    sb_init(&sb);
    sb_printf(&sb, "{\"game_id\":\"%s\",\"revision\":%d,\"digest\":\"%s\",\"count\":%d,\"bytes\":%lld,\"files\":[",
              game_id, revision, m->digest, m->count, m->bytes);
    for (i = 0; i < m->count; i++) {
        sb_printf(&sb, "%s{\"p\":\"", i ? "," : "");
        sb_puts_json(&sb, m->files[i].path);
        sb_printf(&sb, "\",\"h\":\"%s\",\"s\":%lld}", m->files[i].hash, m->files[i].size);
    }
    sb_puts(&sb, "]}\n");

    v2_path(game_id, "manifest.json", name, sizeof(name));
    ok = remote_write_all(c, name, sb.buf, (int)sb.len);
    sb_free(&sb);
    return ok;
}

int v2_index_read(const Config* c,const char* game_id,V2HistEntry* out,int max){HistorySnapshot snapshot;int i,n=0;if(!history_load(c,game_id,&snapshot))return -1;for(i=0;i<snapshot.count&&n<max;i++)if(!snapshot.pending[i])out[n++]=snapshot.entries[i];return n;}

void v2_history_name(const char* game_id, const V2HistEntry* e, char* out, int cb) {
    char leaf[200];
    _snprintf_s(leaf, sizeof(leaf), _TRUNCATE, "%d-%s-%s.zip", e->revision, e->device, e->stamp);
    v2_hist_path(game_id, leaf, out, cb);
}

int v2_index_add(const Config* c,const char* game_id,const V2HistEntry* entry){HistorySnapshot snapshot;int i;if(!history_load(c,game_id,&snapshot)||entry->revision!=snapshot.head.revision)return 0;for(i=0;i<snapshot.count;i++)if(snapshot.entries[i].revision==entry->revision)return !snapshot.pending[i]&&snapshot.entries[i].parent==entry->parent&&snapshot.entries[i].bytes==entry->bytes&&!strcmp(snapshot.entries[i].device,entry->device);if(snapshot.count>=V2_MAX_HISTORY)return 0;for(i=snapshot.count;i>0;i--){snapshot.entries[i]=snapshot.entries[i-1];snapshot.pending[i]=snapshot.pending[i-1];}snapshot.entries[0]=*entry;snapshot.pending[0]=0;snapshot.count++;return history_store(c,game_id,&snapshot);}

int v2_manifest_digest(const Config* c, const char* game_id, char* digest, int cb) {
    char name[300];
    char* text;
    Json j;
    int ok = 0;

    digest[0] = 0;
    v2_path(game_id, "manifest.json", name, sizeof(name));
    remote_read_all(c, name, &text, NULL);
    if (!text) return 0;
    if (json_parse(&j, text, (int)strlen(text)) > 0) {
        json_str(&j, json_get(&j, json_root(&j), "digest"), digest, cb);
        ok = digest[0] != 0;
        json_free(&j);
    }
    free(text);
    return ok;
}

int v2_history_fetch(const Config* c, const char* game_id, int revision, const wchar_t* dst_zip) {
    V2HistEntry list[V2_MAX_HISTORY];
    char leaf[160];
    char name[400];
    int n, i;

    n = v2_index_read(c, game_id, list, V2_MAX_HISTORY);
    for (i = 0; i < n; i++) {
        if (list[i].revision == revision) {
            _snprintf_s(leaf, sizeof(leaf), _TRUNCATE, "%d-%s-%s.zip",
                        list[i].revision, list[i].device, list[i].stamp);
            v2_hist_path(game_id, leaf, name, sizeof(name));
            return transport_read(c, name, dst_zip) == 1;
        }
    }
    return 0;
}

int v2_prune(const Config* c,const char* game_id,int keep){HistorySnapshot snapshot;CleanupPlan plan;Preferences p=preferences_get();int removed=0,failed=0,committed=0;if(!history_load(c,game_id,&snapshot)){LOGW("history: unsafe or unavailable index; automatic cleanup refused");return 0;}if(snapshot.count&&snapshot.entries[0].revision>=snapshot.head.revision)return 0;p.history_keep=keep;cleanup_plan(&snapshot,&p,&plan);if(!plan.count)return 1;return cleanup_execute(c,game_id,&snapshot,&plan,&removed,&failed,&committed);}
/* Strict history parsing also protects automatic pruning from hostile names. */
static int safe_game_id(const char* id){size_t i,n=id?strlen(id):0;if(!n||n>=64||!_stricmp(id,"backup"))return 0;for(i=0;i<n;i++)if(!((id[i]>='a'&&id[i]<='z')||(id[i]>='A'&&id[i]<='Z')||(id[i]>='0'&&id[i]<='9')||id[i]=='-'||id[i]=='_'))return 0;return 1;}
static int number(const Json* j,int object,const char* key,long long max,long long* value){int t=json_get(j,object,key),i;long long n=0;if(t<0||j->toks[t].type!=JSMN_PRIMITIVE||j->toks[t].start==j->toks[t].end)return 0;for(i=j->toks[t].start;i<j->toks[t].end;i++){int digit=j->js[i]-'0';if(digit<0||digit>9||n>(max-digit)/10)return 0;n=n*10+digit;}*value=n;return 1;}
static int field(const Json* j,int object,const char* key,char* out,int cb){int t=json_get(j,object,key);if(t<0||j->toks[t].type!=JSMN_STRING||j->toks[t].end-j->toks[t].start>=cb)return 0;json_str(j,t,out,cb);return out[0]!=0;}
static int safe_device(const char* value){size_t i,n=strlen(value);if(!n||n>=64||strstr(value,".."))return 0;for(i=0;i<n;i++)if((unsigned char)value[i]<32||strchr("\\/:<>\"|?*",value[i]))return 0;return 1;}
static int stamp_time(const char* text,time_t* result){int y,m,d,h,minute,sec,i;struct tm tm={0};time_t t;if(strlen(text)!=15)return 0;for(i=0;i<15;i++)if(i==8?text[i]!='-':text[i]<'0'||text[i]>'9')return 0;if(sscanf_s(text,"%4d%2d%2d-%2d%2d%2d",&y,&m,&d,&h,&minute,&sec)!=6||y<1970||y>3000||m<1||m>12||d<1||d>31||h>23||minute>59||sec>59)return 0;tm.tm_year=y-1900;tm.tm_mon=m-1;tm.tm_mday=d;tm.tm_hour=h;tm.tm_min=minute;tm.tm_sec=sec;tm.tm_isdst=-1;t=mktime(&tm);if(t==(time_t)-1||tm.tm_year!=y-1900||tm.tm_mon!=m-1||tm.tm_mday!=d||tm.tm_hour!=h||tm.tm_min!=minute||tm.tm_sec!=sec)return 0;if(result)*result=t;return 1;}
static int same_head(const V2Head* a,const V2Head* b){return a->exists==b->exists&&a->revision==b->revision&&a->parent==b->parent&&a->files==b->files&&a->bytes==b->bytes&&!strcmp(a->device,b->device)&&!strcmp(a->written_at,b->written_at);}
static int history_load(const Config* c,const char* id,HistorySnapshot* out){char name[300],*raw=NULL;int size=0,rc,root,group,i,j,ok=1;Json json;SsRequest grammar;V2Head after;unsigned char hash[32];Sha256 digest;memset(out,0,sizeof(*out));if(!safe_game_id(id)||v2_head_read(c,id,&out->head)<0)return 0;if(out->head.exists&&(out->head.parent<0||out->head.parent>=out->head.revision||out->head.bytes<0||out->head.bytes>LLONG_MAX/128||out->head.files<0))return 0;v2_hist_path(id,"index.json",name,sizeof(name));rc=remote_read_all(c,name,&raw,&size);if(rc<0)return 0;if(rc==0){strcpy_s(out->fingerprint,sizeof(out->fingerprint),"absent");return v2_head_read(c,id,&after)>=0&&same_head(&out->head,&after);}if(size<=0||size>131072||!out->head.exists){free(raw);return 0;}grammar.p=raw;grammar.end=raw+size;if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,raw,size,NULL,0)||!ss_value(&grammar,0)){free(raw);return 0;}ss_ws(&grammar);if(grammar.p!=grammar.end||json_parse(&json,raw,size)<=0){free(raw);return 0;}root=json_root(&json);
for(group=0;ok&&group<2;group++){int array=json_get(&json,root,group?"cleanup_pending":"entries");if(group&&array<0)continue;if(array<0||json.toks[array].type!=JSMN_ARRAY||json_len(&json,array)>V2_MAX_HISTORY-out->count){ok=0;break;}for(i=0;ok&&i<json_len(&json,array);i++){V2HistEntry* e=&out->entries[out->count];int item=json_at(&json,array,i);long long revision,parent,bytes;if(!number(&json,item,"revision",INT_MAX,&revision)||!revision||revision>out->head.revision||!number(&json,item,"parent",INT_MAX,&parent)||parent>=revision||!number(&json,item,"bytes",LLONG_MAX/128,&bytes)||!field(&json,item,"device",e->device,sizeof(e->device))||!safe_device(e->device)||!field(&json,item,"stamp",e->stamp,sizeof(e->stamp))||!stamp_time(e->stamp,NULL)){ok=0;break;}e->revision=(int)revision;e->parent=(int)parent;e->bytes=bytes;for(j=0;j<out->count;j++)if(out->entries[j].revision==e->revision)ok=0;if(ok){out->pending[out->count]=group;out->count++;}}}
json_free(&json);if(ok){for(i=1;i<out->count;i++){V2HistEntry entry=out->entries[i];int pending=out->pending[i];j=i;while(j>0&&out->entries[j-1].revision<entry.revision){out->entries[j]=out->entries[j-1];out->pending[j]=out->pending[j-1];j--;}out->entries[j]=entry;out->pending[j]=pending;}if(out->count&&out->pending[0])ok=0;sha256_init(&digest);sha256_update(&digest,raw,size);sha256_final(&digest,hash);sha256_hex(hash,out->fingerprint,sizeof(out->fingerprint));}free(raw);return ok&&v2_head_read(c,id,&after)>=0&&same_head(&out->head,&after);}
static int history_store(const Config* c,const char* id,const HistorySnapshot* snapshot){SB raw;char name[300];int group,i,n,ok;sb_init(&raw);sb_putc(&raw,'{');for(group=0;group<2;group++){if(group)sb_putc(&raw,',');sb_printf(&raw,"\"%s\":[",group?"cleanup_pending":"entries");n=0;for(i=0;i<snapshot->count;i++)if(snapshot->pending[i]==group){const V2HistEntry* e=&snapshot->entries[i];if(n++)sb_putc(&raw,',');sb_printf(&raw,"{\"revision\":%d,\"parent\":%d,\"bytes\":%lld,\"device\":\"",e->revision,e->parent,e->bytes);sb_puts_json(&raw,e->device);sb_puts(&raw,"\",\"stamp\":\"");sb_puts_json(&raw,e->stamp);sb_puts(&raw,"\"}");}sb_putc(&raw,']');}sb_putc(&raw,'}');v2_hist_path(id,"index.json",name,sizeof(name));ok=raw.ok&&remote_write_all(c,name,raw.buf,(int)raw.len);sb_free(&raw);return ok;}
/* Reasons: protected, retained, count, age, size, previously pending. */
static void cleanup_plan(const HistorySnapshot* snapshot,const Preferences* p,CleanupPlan* plan){int i,position=0,cut=0,keep=p->history_keep;long long bytes=0;time_t now=time(NULL);memset(plan,0,sizeof(*plan));if(keep<1)keep=1;if(keep>V2_MAX_HISTORY)keep=V2_MAX_HISTORY;for(i=0;i<snapshot->count;i++){const V2HistEntry* e=&snapshot->entries[i];time_t stamp;plan->total+=e->bytes;if(snapshot->pending[i]){plan->remove[i]=1;plan->reason[i]=5;}else if(position++==0){plan->reason[i]=0;bytes+=e->bytes;}else{if(!cut){if(position>keep)cut=2;else if(p->history_days&&stamp_time(e->stamp,&stamp)&&difftime(now,stamp)>p->history_days*86400.0)cut=3;else if(p->history_mib&&bytes+e->bytes>(long long)p->history_mib*1024*1024)cut=4;}if(cut){plan->remove[i]=1;plan->reason[i]=cut;}else{plan->reason[i]=1;bytes+=e->bytes;}}if(plan->remove[i]){plan->count++;plan->bytes+=e->bytes;}}}
static int unchanged_snapshot(const HistorySnapshot* a,const HistorySnapshot* b){return same_head(&a->head,&b->head)&&!strcmp(a->fingerprint,b->fingerprint);}
static int cleanup_execute(const Config* c,const char* id,const HistorySnapshot* original,const CleanupPlan* plan,int* removed,int* failed,int* committed){HistorySnapshot fresh,journal,remaining;int i;char name[400];*removed=*failed=*committed=0;if(!plan->count)return 1;if(!history_load(c,id,&fresh)||!unchanged_snapshot(original,&fresh))return 0;journal=*original;for(i=0;i<journal.count;i++)if(plan->remove[i])journal.pending[i]=1;if(!history_store(c,id,&journal))return 0;*committed=1;remaining=journal;remaining.count=0;for(i=0;i<journal.count;i++){int keep=1;if(journal.pending[i]){v2_history_name(id,&journal.entries[i],name,sizeof(name));if(transport_delete(c,name)){(*removed)++;keep=0;}else(*failed)++;}if(keep){remaining.entries[remaining.count]=journal.entries[i];remaining.pending[remaining.count]=journal.pending[i];remaining.count++;}}if(!history_store(c,id,&remaining))return 0;return *failed==0;}
static int protected_archive(const Config* c,const char* id,const HistorySnapshot* snapshot){wchar_t temp[SS_PATH_MAX],leaf[100];char name[400];V2Manifest contents;int i,ok=1;for(i=0;i<snapshot->count;i++)if(!snapshot->pending[i])break;if(i==snapshot->count)return snapshot->count==0;_snwprintf_s(leaf,_countof(leaf),_TRUNCATE,L"cleanup-check-%lu-%llu.zip",GetCurrentProcessId(),GetTickCount64());ss_temp_file(leaf,temp,_countof(temp));v2_history_name(id,&snapshot->entries[i],name,sizeof(name));memset(&contents,0,sizeof(contents));ok=transport_read(c,name,temp)==1&&zip_manifest(temp,&contents)&&contents.bytes==snapshot->entries[i].bytes;v2_free(&contents);DeleteFileW(temp);return ok;}
typedef struct {int valid,transport;char token[65],id[64];wchar_t remote[SS_PATH_MAX],rclone[SS_PATH_MAX],binary[SS_PATH_MAX],path[SS_PATH_MAX];Preferences rules;HistorySnapshot snapshot;CleanupPlan plan;ULONGLONG expires;} PreparedCleanup;
static PreparedCleanup cleanup;
static void cleanup_error(SB* out,const char* message){sb_puts(out,"{\"ok\":false,\"error\":\"");sb_puts_json(out,message);sb_puts(out,"\"}");}
void v2_cleanup_discard(const char* ticket){if(ticket&&!strcmp(ticket,cleanup.token))memset(&cleanup,0,sizeof(cleanup));}
void v2_cleanup_preview(const Config* c,int index,SB* out){HistorySnapshot snapshot,fresh;CleanupPlan plan;Preferences rules=preferences_get();unsigned char random[32];int i;static const char* reasons[]={"protected","retained","count","age","size","pending"};memset(&cleanup,0,sizeof(cleanup));if(index<0||index>=c->game_count){cleanup_error(out,"Jogo não encontrado.");return;}if(!history_load(c,c->games[index].id,&snapshot)){cleanup_error(out,"O histórico está indisponível ou contém dados inválidos. Nenhum backup foi removido.");return;}if(snapshot.count&&snapshot.entries[0].revision>=snapshot.head.revision){cleanup_error(out,"Há uma publicação pendente no histórico. Conclua a sincronização antes de limpar.");return;}cleanup_plan(&snapshot,&rules,&plan);if(plan.count&&(!protected_archive(c,c->games[index].id,&snapshot)||!history_load(c,c->games[index].id,&fresh)||!unchanged_snapshot(&snapshot,&fresh))){cleanup_error(out,"A revisão anterior protegida não pôde ser validada ou o histórico mudou. Nenhum backup foi removido.");return;}if(BCryptGenRandom(NULL,random,sizeof(random),BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0){cleanup_error(out,"Não foi possível proteger a confirmação.");return;}for(i=0;i<32;i++)sprintf_s(cleanup.token+i*2,3,"%02x",random[i]);cleanup.snapshot=snapshot;cleanup.plan=plan;cleanup.rules=rules;cleanup.transport=c->transport;strcpy_s(cleanup.id,sizeof(cleanup.id),c->games[index].id);wcscpy_s(cleanup.remote,SS_PATH_MAX,c->remote);wcscpy_s(cleanup.rclone,SS_PATH_MAX,c->rclone_remote);wcscpy_s(cleanup.binary,SS_PATH_MAX,c->rclone_path);wcscpy_s(cleanup.path,SS_PATH_MAX,c->games[index].path);cleanup.expires=GetTickCount64()+600000;cleanup.valid=1;
sb_printf(out,"{\"ok\":true,\"ticket\":\"%s\",\"expiresInSeconds\":600,\"currentRevision\":%d,\"currentBytes\":%lld,\"historyBytes\":%lld,\"eligibleBytes\":%lld,\"eligibleCount\":%d,\"historyCount\":%d,\"keep\":%d,\"days\":%d,\"mib\":%d,\"entries\":[",cleanup.token,snapshot.head.revision,snapshot.head.bytes,plan.total,plan.bytes,plan.count,snapshot.count,rules.history_keep,rules.history_days,rules.history_mib);for(i=0;i<snapshot.count;i++){const V2HistEntry* e=&snapshot.entries[i];if(i)sb_putc(out,',');sb_printf(out,"{\"revision\":%d,\"bytes\":%lld,\"remove\":%s,\"pending\":%s,\"reason\":\"%s\",\"device\":\"",e->revision,e->bytes,plan.remove[i]?"true":"false",snapshot.pending[i]?"true":"false",reasons[plan.reason[i]]);sb_puts_json(out,e->device);sb_puts(out,"\",\"stamp\":\"");sb_puts_json(out,e->stamp);sb_puts(out,"\"}");}sb_puts(out,"]}");}
void v2_cleanup_apply(const Config* c,int index,const char* ticket,SB* out){HistorySnapshot fresh;PreparedCleanup prepared;Preferences rules=preferences_get();int removed=0,failed=0,committed=0,ok;if(!cleanup.valid||!ticket||strlen(ticket)!=64||strcmp(ticket,cleanup.token)||index<0||index>=c->game_count||strcmp(cleanup.id,c->games[index].id)){cleanup_error(out,"A prévia não é mais válida. Analise o histórico novamente.");return;}prepared=cleanup;memset(&cleanup,0,sizeof(cleanup));if(GetTickCount64()>prepared.expires||c->transport!=prepared.transport||wcscmp(c->remote,prepared.remote)||wcscmp(c->rclone_remote,prepared.rclone)||wcscmp(c->rclone_path,prepared.binary)||wcscmp(c->games[index].path,prepared.path)||rules.history_keep!=prepared.rules.history_keep||rules.history_days!=prepared.rules.history_days||rules.history_mib!=prepared.rules.history_mib||!history_load(c,prepared.id,&fresh)||!unchanged_snapshot(&prepared.snapshot,&fresh)||!protected_archive(c,prepared.id,&fresh)){cleanup_error(out,"O destino, as regras ou o histórico mudaram, ou a revisão protegida ficou indisponível. Analise novamente; nenhum backup foi removido.");return;}ok=cleanup_execute(c,prepared.id,&fresh,&prepared.plan,&removed,&failed,&committed);sb_printf(out,"{\"ok\":%s,\"removed\":%d,\"failed\":%d,\"pendingRecorded\":%s",ok?"true":"false",removed,failed,committed?"true":"false");if(!ok)sb_puts(out,",\"error\":\"A limpeza não terminou. As pendências registradas podem ser verificadas em uma nova análise; as revisões protegidas foram mantidas.\"");sb_putc(out,'}');if(removed)events_append("cleanup",prepared.id,c->games[index].name,0);}
