#include "gameinfo.h"
extern "C" {
#include "json.h"
#include "sha256.h"
#include "preferences.h"
#include "ports.h"
}
#include <winhttp.h>
#include <string>
#include <cstdio>
#include <vector>
#pragma comment(lib, "winhttp.lib")
namespace {
const int PATH_CAP = 1024;
const size_t LIMIT = 192 * 1024;


struct Http { HINTERNET handle; explicit Http(HINTERNET h) : handle(h) {} ~Http() { if (handle) WinHttpCloseHandle(handle); } };
bool format(const std::string& raw, unsigned id, SB* out, bool cached, bool stale) {
    Json json;
    if (raw.empty() || json_parse(&json, raw.c_str(), static_cast<int>(raw.size())) <= 0) return false;
    char key[32]; sprintf_s(key, "%u", id);
    int app = json_get(&json, json_root(&json), key);
    int data = json_get(&json, app, "data");
    bool valid = json_bool(&json, json_get(&json, app, "success"), 0) && data >= 0 && json.toks[data].type == JSMN_OBJECT && json_get(&json, data, "name") >= 0;
    if (valid && out) {
        sb_printf(out, "{\"ok\":true,\"source\":\"Steam\",\"cached\":%s,\"stale\":%s,\"data\":", cached ? "true" : "false", stale ? "true" : "false");
        sb_putn(out, json.js + json.toks[data].start, json.toks[data].end - json.toks[data].start);
        sb_putc(out, '}');
    }
    json_free(&json);
    return valid;
}
std::string read_cache(const wchar_t* file, bool& fresh) {
    WIN32_FILE_ATTRIBUTE_DATA attr;
    fresh = false;
    if (!GetFileAttributesExW(file, GetFileExInfoStandard, &attr) || attr.nFileSizeHigh || !attr.nFileSizeLow || attr.nFileSizeLow > LIMIT) return {};
    FILETIME now; GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER current, modified;
    current.LowPart = now.dwLowDateTime; current.HighPart = now.dwHighDateTime;
    modified.LowPart = attr.ftLastWriteTime.dwLowDateTime; modified.HighPart = attr.ftLastWriteTime.dwHighDateTime;
    fresh = current.QuadPart >= modified.QuadPart && current.QuadPart - modified.QuadPart < 24ULL * 60 * 60 * 10000000;
    FILE* stream = _wfopen(file, L"rb");
    if (!stream) return {};
    std::string raw(attr.nFileSizeLow, '\0');
    size_t got = fread(&raw[0], 1, raw.size(), stream);
    fclose(stream); raw.resize(got); return raw;
}
bool download_host(const wchar_t* host, const wchar_t* url, std::string& body) {
    Http session(WinHttpOpen(L"SaveSync/0.1 (Windows desktop; game metadata)", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session.handle) return false;
    if (wcscmp(host, L"store.steampowered.com") == 0) WinHttpSetTimeouts(session.handle, 3000, 4000, 5000, 5000); else WinHttpSetTimeouts(session.handle, 1000, 1500, 2500, 2500);
    Http connection(WinHttpConnect(session.handle, host, INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!connection.handle) return false;
    Http request(WinHttpOpenRequest(connection.handle, L"GET", url, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    if (!request.handle || !WinHttpSendRequest(request.handle, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(request.handle, nullptr)) return false;
    DWORD status = 0, size = sizeof(status);
    if (!WinHttpQueryHeaders(request.handle, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX) || status != 200) return false;
    body.clear();
    for (;;) {
        char block[8192]; DWORD got = 0;
        if (!WinHttpReadData(request.handle, block, sizeof(block), &got)) return false;
        if (!got) return !body.empty();
        if (body.size() + got > LIMIT) return false;
        body.append(block, got);
    }
}
bool download(unsigned id, std::string& body) {
    wchar_t url[256];
    swprintf_s(url, L"/api/appdetails?appids=%u&l=brazilian&filters=basic,developers,publishers,genres,release_date", id);
    return download_host(L"store.steampowered.com", url, body);
}
void save_cache(const wchar_t* file, const std::string& raw) {
    wchar_t temp[PATH_CAP];
    swprintf_s(temp, L"%ls.%lu.%lu.tmp", file, GetCurrentProcessId(), GetCurrentThreadId());
    FILE* stream = _wfopen(temp, L"wb");
    if (!stream) return;
    bool ok = fwrite(raw.data(), 1, raw.size(), stream) == raw.size();
    if (fclose(stream)) ok = false;
    if (ok) MoveFileExW(temp, file, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    DeleteFileW(temp);
}
}
static bool steam_info(unsigned steam_id, SB* out, bool refresh) {
    if (!steam_id) return false;
    wchar_t data[PATH_CAP], cache[PATH_CAP], file[PATH_CAP], leaf[64];
    ss_data_dir(data, PATH_CAP); ss_path_join(data, L"game-info", cache, PATH_CAP); ss_ensure_dir(cache);
    swprintf_s(leaf, L"%u.json", steam_id); ss_path_join(cache, leaf, file, PATH_CAP);
    bool fresh = false;
    std::string previous = read_cache(file, fresh);
    if (!refresh && fresh && format(previous, steam_id, out, true, false)) return true;
    std::string downloaded;
    if (download(steam_id, downloaded) && format(downloaded, steam_id, nullptr, false, false)) {
        save_cache(file, downloaded); format(downloaded, steam_id, out, false, false); return true;
    }
    if (format(previous, steam_id, out, true, true)) return true;
    return false;
}

namespace {
std::wstring wide(const std::string& value) {
    int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.c_str(), -1, nullptr, 0);
    if (!count) return {};
    std::wstring text(count, 0); MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.c_str(), -1, &text[0], count); text.resize(count-1); return text;
}
std::wstring normalized(const char* value) {
    auto text = wide(value); std::wstring result;
    if (!text.empty()) CharLowerBuffW(&text[0], static_cast<DWORD>(text.size()));
    for (wchar_t ch : text) { WORD type = 0; if (GetStringTypeW(CT_CTYPE1, &ch, 1, &type) && (type & (C1_ALPHA | C1_DIGIT))) result.push_back(ch); }
    return result;
}
std::string encoded(const std::string& text) {
    const char* hex = "0123456789ABCDEF"; std::string value;
    for (unsigned char ch : text) {
        if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.') value.push_back(ch);
        else if (ch == ' ') value.push_back('_');
        else { value.push_back('%'); value.push_back(hex[ch>>4]); value.push_back(hex[ch&15]); }
    }
    return value;
}
bool wiki_format(const std::string& raw, const char* expected, SB* out, bool cached, bool stale, bool require_image, bool emulator) {
    Json json;
    if (raw.empty() || json_parse(&json, raw.c_str(), static_cast<int>(raw.size())) <= 0) return false;
    int root = json_root(&json);
    char title[512] = {0}, description[2048] = {0}, extract[16384] = {0}, kind[64] = {0}, image[4096] = {0}, page[2048] = {0};
    json_str(&json, json_get(&json, root, "title"), title, sizeof(title));
    json_str(&json, json_get(&json, root, "description"), description, sizeof(description));
    json_str(&json, json_get(&json, root, "extract"), extract, sizeof(extract));
    json_str(&json, json_get(&json, root, "type"), kind, sizeof(kind));
    int pic = json_get(&json, root, "originalimage");
    if (pic < 0) pic = json_get(&json, root, "thumbnail");
    json_str(&json, json_get(&json, pic, "source"), image, sizeof(image));
    int urls = json_get(&json, root, "content_urls"), desktop = json_get(&json, urls, "desktop");
    json_str(&json, json_get(&json, desktop, "page"), page, sizeof(page));
    auto requested = normalized(expected), actual = normalized(title);
    bool matches = actual == requested;
    for (const char* suffix : {"video game", "jogo eletrônico", "emulator", "emulador"}) if (actual == requested + normalized(suffix)) matches = true;
    auto context = normalized((std::string(description) + " " + extract).c_str());
    bool relevant = context.find(L"jogo") != std::wstring::npos || context.find(L"videogame") != std::wstring::npos || context.find(L"emulador") != std::wstring::npos || context.find(L"emulator") != std::wstring::npos;
    const bool emulator_page = context.find(L"emulador") != std::wstring::npos || context.find(L"emulator") != std::wstring::npos || actual.find(L"emulator") != std::wstring::npos || actual.find(L"emulador") != std::wstring::npos;
    if (emulator) relevant = emulator_page;
    else if (emulator_page) relevant = false;
    bool valid = !requested.empty() && matches && relevant && extract[0] && strcmp(kind, "disambiguation") != 0;
    if (strncmp(image, "https://upload.wikimedia.org/", 29) != 0 && strncmp(image, "https://thumb.wikimedia.org/", 28) != 0) image[0] = 0;
    if (require_image && !image[0]) valid = false;
    if (valid && out) {
        sb_printf(out, "{\"ok\":true,\"source\":\"Wikipedia\",\"cached\":%s,\"stale\":%s,\"sourceUrl\":\"", cached ? "true" : "false", stale ? "true" : "false");
        sb_puts_json(out, page); sb_puts(out, "\",\"data\":{\"name\":\""); sb_puts_json(out, title);
        sb_puts(out, "\",\"short_description\":\""); sb_puts_json(out, extract);
        sb_puts(out, "\",\"header_image\":\""); sb_puts_json(out, image);
        sb_puts(out, "\",\"source_url\":\""); sb_puts_json(out, page);
        int width = static_cast<int>(json_int(&json, json_get(&json, pic, "width"), 0)), height = static_cast<int>(json_int(&json, json_get(&json, pic, "height"), 0));
        sb_printf(out, "\",\"image_fit\":\"%s\"}}", emulator || height > width ? "contain" : "cover");
    }
    json_free(&json); return valid;
}
bool wiki_info(const char* name, SB* out, bool refresh, bool emulator) {
    wchar_t data[PATH_CAP], cache[PATH_CAP], file[PATH_CAP];
    char digest[65]; unsigned char bytes[32]; Sha256 sha;
    sha256_init(&sha); sha256_update(&sha, name, strlen(name)); sha256_final(&sha, bytes); sha256_hex(bytes, digest, sizeof(digest));
    ss_data_dir(data, PATH_CAP); ss_path_join(data, L"game-info", cache, PATH_CAP); ss_ensure_dir(cache);
    auto leaf = (emulator ? L"wiki-emulator-v2-" : L"wiki-game-v2-") + wide(digest) + L".json"; ss_path_join(cache, leaf.c_str(), file, PATH_CAP);
    bool fresh = false; std::string previous = read_cache(file, fresh);
    if (!refresh && fresh && wiki_format(previous, name, out, true, false, true, emulator)) return true;
    std::string fallback; ULONGLONG started = GetTickCount64();
    const wchar_t* languages[] = { emulator ? L"en.wikipedia.org" : L"pt.wikipedia.org", emulator ? L"pt.wikipedia.org" : L"en.wikipedia.org" };
    const std::vector<const char*> suffixes = emulator ? std::vector<const char*>{" (emulator)", " (emulador)", ""} : std::vector<const char*>{"", " (video game)"};
    for (const wchar_t* language : languages) {
        for (const char* suffix : suffixes) {
            if (GetTickCount64() - started > 15000) break;
            auto page = L"/api/rest_v1/page/summary/" + wide(encoded(std::string(name) + suffix));
            std::string raw;
            if (!download_host(language, page.c_str(), raw)) continue;
            if (wiki_format(raw, name, nullptr, false, false, true, emulator)) {
                save_cache(file, raw); wiki_format(raw, name, out, false, false, true, emulator); return true;
            }
            if (fallback.empty() && wiki_format(raw, name, nullptr, false, false, false, emulator)) fallback = raw;
        }
    }
    if (!fallback.empty()) { save_cache(file, fallback); return wiki_format(fallback, name, out, false, false, false, emulator); }
    return wiki_format(previous, name, out, true, true, false, emulator);
}
}
extern "C" void gameinfo_get(unsigned steam_id, SB* out) {
    if(!preferences_get().metadata_online){sb_puts(out,"{\"ok\":false,\"disabled\":true}");return;}

    if (!steam_info(steam_id, out, false)) sb_puts(out, "{\"ok\":false,\"error\":\"Informações da Steam indisponíveis. Seus saves continuam acessíveis.\"}");
}
extern "C" void gameinfo_get_game(const char* name, const char* exe, unsigned steam_id, int refresh, SB* out) {
    if(!preferences_get().metadata_online){sb_puts(out,"{\"ok\":false,\"disabled\":true}");return;}

    if (steam_id && steam_info(steam_id, out, refresh != 0)) return;
    char canonical[128];if(name&&exe&&ports_metadata_name(name,exe,canonical,sizeof(canonical)))name=canonical;
    const auto title = normalized(name ? name : ""), binary = normalized(exe ? exe : "");
    bool emulator = false;
    for (const char* known : {"citron", "eden", "sudachi", "dolphin", "pcsx2", "rpcs3", "retroarch", "cemu", "yuzu", "suyu", "ryujinx", "ppsspp", "duckstation", "citra", "melonds", "xemu", "epsxe", "snes9x", "mgba", "project64"}) {
        const auto key = normalized(known);
        if (!steam_id && title == key) emulator = true;
    }
    std::string clean=name?name:"";for(const char* mark:{"™","®","©"}){size_t at;while((at=clean.find(mark))!=std::string::npos)clean.erase(at,strlen(mark));}while(!clean.empty()&&clean.back()==' ')clean.pop_back();
    if (!clean.empty() && wiki_info(clean.c_str(), out, refresh != 0, emulator)) return;
    sb_puts(out, "{\"ok\":false,\"error\":\"Não foi encontrada uma fonte confiável para este título. Seus saves continuam acessíveis.\"}");
}
