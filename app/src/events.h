/* events: append-only journal of sync activity, backing the history timeline. */
#pragma once
#ifndef SS_EVENTS_H
#define SS_EVENTS_H

#include "util.h"

/* kind: "upload" | "download" | "restore" | "conflict" | "detect" */
void events_append(const char* kind, const char* game_id, const char* game_name, long long bytes);

/* Appends the last `max` events (newest first) as JSON objects into `out`. */
void events_timeline(int max, SB* out);

#endif
