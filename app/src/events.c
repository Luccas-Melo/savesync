#include "game_catalog.h"
#include "events.h"
#include "util.h"
#include "json.h"

#include <stdlib.h>
#include <string.h>

#define EVENTS_MAX_BYTES (256 * 1024)
#define EVENTS_MAX_LINES 200

static void events_path(wchar_t* out, int cch) {
    wchar_t dir[1024];
    ss_data_dir(dir, 1024);
    ss_ensure_dir(dir);
    ss_path_join(dir, L"events.jsonl", out, cch);
}

void events_append(const char* kind, const char* game_id, const char* game_name, long long bytes) {
    wchar_t path[1024];
    FILE* f;
    char iso[64];
    FILETIME now;

    events_path(path, 1024);

    /* keep the journal bounded: rotate when it grows past the cap */
    {
        WIN32_FILE_ATTRIBUTE_DATA fad;
        if (GetFileAttributesExW(path, GetFileExInfoStandard, &fad)) {
            unsigned long long size = ((unsigned long long)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
            if (size > EVENTS_MAX_BYTES) {
                wchar_t old[1100];
                _snwprintf_s(old, 1100, _TRUNCATE, L"%ls.1", path);
                MoveFileExW(path, old, MOVEFILE_REPLACE_EXISTING);
            }
        }
    }

    ft_now(&now);
    ft_to_iso8601(&now, iso, sizeof(iso));

    f = _wfopen(path, L"a");
    if (!f) return;
    fprintf(f, "{\"ts\":\"%s\",\"kind\":\"%s\",\"id\":\"%s\",\"name\":\"%s\",\"bytes\":%lld}\n",
            iso, kind, game_id, game_name, bytes);
    fclose(f);
}

void events_timeline(int max, SB* out) {
    wchar_t path[1024];
    FILE* f;
    static char buf[EVENTS_MAX_BYTES + 4096];
    size_t n = 0;
    char* lines[EVENTS_MAX_LINES];
    int count = 0;
    int i;

    events_path(path, 1024);
    f = _wfopen(path, L"rb");
    if (!f) return;
    n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    if (n == 0) return;
    buf[n] = 0;

    /* collect line starts, keeping the newest ones */
    {
        char* p = buf;
        while (*p) {
            char* nl = strchr(p, '\n');
            if (nl) *nl = 0;
            if (*p == '{') {
                if (count == EVENTS_MAX_LINES) {
                    memmove(lines, lines + 1, (EVENTS_MAX_LINES - 1) * sizeof(char*));
                    count--;
                }
                lines[count++] = p;
            }
            if (!nl) break;
            p = nl + 1;
        }
    }

    /* newest first, up to max */
    {
        int emitted = 0;
        int first = 1;
        for (i = count - 1; i >= 0 && emitted < max; i--) {
            Json j;
            if (json_parse(&j, lines[i], (int)strlen(lines[i])) <= 0) continue;
            {
                int root = json_root(&j);
                char ts[64] = { 0 }, kind[32] = { 0 }, id[64] = { 0 }, name[128] = { 0 };
                long long bytes = json_int(&j, json_get(&j, root, "bytes"), 0);

                json_str(&j, json_get(&j, root, "ts"), ts, sizeof(ts));
                json_str(&j, json_get(&j, root, "kind"), kind, sizeof(kind));
                json_str(&j, json_get(&j, root, "id"), id, sizeof(id));
                json_str(&j, json_get(&j, root, "name"), name, sizeof(name));

                if (!first) sb_putc(out, ',');
                first = 0;
                sb_puts(out, "{\"ts\":\"");
                sb_puts_json(out, ts);
                sb_puts(out, "\",\"kind\":\"");
                sb_puts_json(out, kind);
                sb_puts(out, "\",\"id\":\"");
                sb_puts_json(out, id);
                sb_puts(out, "\",\"name\":\"");
                {char display[128];catalog_display_name(name,display,sizeof(display));sb_puts_json(out,display);}
                sb_printf(out, "\",\"bytes\":%lld}", bytes);
                emitted++;
            }
            json_free(&j);
        }
    }
}
