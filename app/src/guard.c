#include "guard.h"
#include "app.h"
#include "util.h"
#include "sync.h"
#include "preferences.h"
#include "process.h"

#include <string.h>

#define GUARD_MAX 128

typedef struct {
    int       running;
    ULONGLONG push_at; /* 0 = nothing pending */
} GuardState;

static GuardState g_state[GUARD_MAX];
static int g_post_delay_sec = 5;

void guard_set_post_delay(int seconds) {
    if (seconds >= 0 && seconds <= 120) g_post_delay_sec = seconds;
}

void guard_reset(void) {
    memset(g_state, 0, sizeof(g_state));
}

int guard_is_running(int game_index) {
    if (game_index < 0 || game_index >= GUARD_MAX) return 0;
    return g_state[game_index].running;
}

static SyncStatus peek_status(Config* c, int index) {
    ScanResult scan;
    GameMeta meta;
    Game* g = &c->games[index];

    scan_dir(g->path, &scan);
    if (!state_read_meta(c, g->id, &meta)) memset(&meta, 0, sizeof(meta));
    return sync_game_status(c, g, &scan, &meta);
}

void guard_tick(void) {
    Config* c = app_config();
    ProcList list;
    ULONGLONG now;
    int i;
    int any = 0;

    if (c->game_count <= 0) return;
    for (i = 0; i < c->game_count && i < GUARD_MAX; i++)
        if (c->games[i].exe[0] && c->games[i].auto_sync) any = 1;
    if (!any) return;

    proc_snapshot(&list);
    now = GetTickCount64();

    for (i = 0; i < c->game_count && i < GUARD_MAX; i++) {
        Game* g = &c->games[i];
        GuardState* s = &g_state[i];
        int running;

        if (!g->exe[0] || !g->auto_sync) continue;

        running = proc_list_has(&list, g->exe);
        if(preferences_paused()){s->running=running;s->push_at=0;continue;}

        if (running && !s->running) {
            SyncStatus pre;

            s->running = 1;
            s->push_at = 0;

            pre = peek_status(c, i);
            if (pre == SYNC_NEEDS_DOWNLOAD && !preferences_paused()) {
                wchar_t msg[256];
                LOGI("lifecycle: %s started - cloud is newer, pulling", g->id);
                sync_one(c, i, 2 /* download */);
                _snwprintf_s(msg, 256, _TRUNCATE, L"Save de %hs atualizado da nuvem.", g->name);
                app_notify(L"SaveSync", msg, 0);
            } else {
                LOGI("lifecycle: %s started - no pull needed (%s)", g->id, sync_status_name(pre));
            }
        } else if (!running && s->running) {
            s->running = 0;
            s->push_at = now + (ULONGLONG)g_post_delay_sec * 1000ULL;
            LOGI("lifecycle: %s exited - push in %ds", g->id, g_post_delay_sec);
        }

        if (!s->running && s->push_at && now >= s->push_at && !preferences_paused()) {
            int rc;
            s->push_at = 0;
            LOGI("lifecycle: %s - pushing after exit", g->id);
            rc = sync_one(c, i, 0);
            if (rc == SYNC_ONE_UPLOADED) {
                wchar_t msg[256];
                _snwprintf_s(msg, 256, _TRUNCATE, L"Save de %hs sincronizado.", g->name);
                app_notify(L"SaveSync", msg, 0);
            } else if(rc==SYNC_ONE_CONFLICT){app_notify(L"SaveSync",L"Há versões diferentes do save. Abra os detalhes do jogo no SaveSync para escolher qual usar.",1);
            } else if (rc == SYNC_ONE_FAILED) {
                wchar_t msg[256];
                _snwprintf_s(msg, 256, _TRUNCATE, L"Falha ao sincronizar o save de %hs.", g->name);
                app_notify(L"SaveSync", msg, 1);
            }
        }
    }
}



