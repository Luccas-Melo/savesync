/* process: lightweight process-name lookup for game lifecycle hooks. */
#pragma once
#ifndef SS_PROCESS_H
#define SS_PROCESS_H

#define SS_MAX_PROCS 512
#define SS_PROC_NAME 96

typedef struct {
    char names[SS_MAX_PROCS][SS_PROC_NAME]; /* lowercase exe names */
    int  count;
} ProcList;

/* Takes one process snapshot (Toolhelp32, ~1 ms). */
void proc_snapshot(ProcList* list);
/* Case-insensitive membership test against a snapshot. */
int  proc_list_has(const ProcList* list, const char* exe_name);
/* Convenience: true when that exe is running right now. */
int  proc_running(const char* exe_name);

#endif
