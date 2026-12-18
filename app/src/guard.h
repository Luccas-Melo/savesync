/* guard: game lifecycle watchdog.
 * Pulls the newest save when a watched process appears, and pushes after it
 * exits (with a grace period so the game can close its file handles). */
#pragma once
#ifndef SS_GUARD_H
#define SS_GUARD_H

void guard_reset(void);   /* forget all state (after config changes) */
void guard_tick(void);    /* call every ~2s from the agent timer */
int  guard_is_running(int game_index);
void guard_set_post_delay(int seconds);

#endif
