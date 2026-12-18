#include "process.h"
#include "util.h"

#include <tlhelp32.h>
#include <string.h>

void proc_snapshot(ProcList* list) {
    HANDLE snap;
    PROCESSENTRY32W pe;

    list->count = 0;
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;

    ZeroMemory(&pe, sizeof(pe));
    pe.dwSize = sizeof(pe);

    if (Process32FirstW(snap, &pe)) {
        do {
            int i;
            if (list->count >= SS_MAX_PROCS) break;
            /* keep it lowercase so comparisons are cheap and predictable */
            for (i = 0; i < SS_PROC_NAME - 1 && pe.szExeFile[i]; i++) {
                wchar_t c = pe.szExeFile[i];
                if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
                if (c > 127) { /* non-ASCII: bail out, we match ASCII names only */
                    i = 0;
                    break;
                }
                list->names[list->count][i] = (char)c;
            }
            if (i == 0) continue;
            list->names[list->count][i] = 0;
            list->count++;
        } while (Process32NextW(snap, &pe));
    }

    CloseHandle(snap);
}

int proc_list_has(const ProcList* list, const char* exe_name) {
    char want[SS_PROC_NAME];
    int i, n = 0;

    if (!exe_name || !exe_name[0]) return 0;

    for (i = 0; i < SS_PROC_NAME - 1 && exe_name[i]; i++) {
        char c = exe_name[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        want[i] = c;
        n++;
    }
    want[n] = 0;

    for (i = 0; i < list->count; i++)
        if (strcmp(list->names[i], want) == 0) return 1;
    return 0;
}

int proc_running(const char* exe_name) {
    ProcList list;
    proc_snapshot(&list);
    return proc_list_has(&list, exe_name);
}
