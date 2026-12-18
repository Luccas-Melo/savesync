#include "update.h"
#include <stdio.h>

static int failures = 0;
static void check(int cond, const char* label) {
    printf("%s: %s\n", cond ? "PASS" : "FAIL", label);
    if (!cond) failures++;
}

int main(void) {
    const char* json =
        "{\"tag_name\":\"v0.2.0\",\"published_at\":\"2026-12-01T10:00:00Z\",\"prerelease\":false,"
        "\"assets\":[{\"name\":\"SaveSync-source.tar.gz\",\"browser_download_url\":\"https://x/source.tar.gz\"},"
        "{\"name\":\"SaveSync-release.zip\",\"browser_download_url\":\"https://x/SaveSync-release.zip\"}]}";
    UpdateInfo info;
    ZeroMemory(&info, sizeof(info));
    check(update_parse_release(json, &info), "parse_release ok");
    check(info.latest[0] == L'v' && wcsstr(info.latest, L"0.2.0") != NULL, "latest parsed v0.2.0");
    check(wcsstr(info.url, L"SaveSync-release.zip") != NULL, "picked zip asset (not tarball)");
    check(wcsstr(info.date, L"01/12/2026") != NULL, "date formatted dd/mm/yyyy");
    check(update_is_newer(L"0.1.0", info.latest) == 1, "0.1.0 < 0.2.0");
    check(update_is_newer(L"0.2.0", info.latest) == 0, "0.2.0 == 0.2.0 (not newer)");
    check(update_is_newer(L"0.3.0", info.latest) == 0, "0.3.0 > 0.2.0 (not older)");

    UpdateInfo live;
    ZeroMemory(&live, sizeof(live));
    int ok = update_check(L"0.1.0", &live);
    wprintf(L"live check ok=%d latest=[%ls] err=[%ls]\n", ok, live.latest, live.error);

    wprintf(failures ? L"\n%d FAILURE(S)\n" : L"\nALL PASS\n", failures);
    return failures ? 1 : 0;
}