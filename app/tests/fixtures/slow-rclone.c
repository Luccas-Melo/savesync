#include <windows.h>
#include <stdio.h>
int main(void) {
    wchar_t path[1024];
    if (GetEnvironmentVariableW(L"SAVESYNC_TEST_CALL_LOG", path, 1024)) {
        HANDLE file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) { const char* line = "slow-read\n"; DWORD wrote; WriteFile(file, line, 10, &wrote, NULL); CloseHandle(file); }
    }
    Sleep(1600);
    return 3;
}