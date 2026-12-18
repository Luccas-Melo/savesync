// webui: hosts the React front-end inside WebView2 and bridges it to api_dispatch.
#include <windows.h>
#include <windowsx.h>
#include <wrl.h>
#include <wrl/event.h>
#include <string>
#include <dwmapi.h>
#include <shobjidl.h>
#include <cctype>
#include <memory>
#include <cmath>
#include "window_frame.h"
#include "window_placement.h"
extern "C" void boot_draw_logo(HDC,const wchar_t*,HICON,int,int,int,float);
extern "C" void boot_draw_spinner(HDC,int,int,int,float);
extern "C" {
#include "json.h"
#include "preferences.h"
#include "app.h"
}

#include "WebView2.h"

#pragma comment(lib, "dwmapi.lib")

#include "webui.h"
#include "api.h"

using namespace Microsoft::WRL;

namespace {

HWND g_hwnd = nullptr;
HICON g_boot_icon = nullptr;
ULONGLONG g_boot_started=0;
constexpr UINT BOOT_TIMER=1203;
ComPtr<ICoreWebView2Controller> g_ctrl;
ComPtr<ICoreWebView2> g_web;
std::wstring g_root;
std::wstring g_userdata;
std::wstring g_artroot;
constexpr UINT SHOW_GAME_STATUS = WM_APP + 73;
volatile LONG g_status_pending = 0;
bool g_status_listener = false;
void publish_game_status() {
    if (g_web && g_status_listener && InterlockedExchange(&g_status_pending, 0))
        g_web->PostWebMessageAsJson(L"{\"kind\":\"show-game-status\"}");
}
bool g_created = false;
bool g_failed = false;
volatile LONG g_starting = 0;

void publish_window_state() {
    if (!g_web || !g_hwnd) return;
    RECT client, outer, work = {};
    GetClientRect(g_hwnd, &client); GetWindowRect(g_hwnd, &outer);
    MONITORINFO monitor = { sizeof(MONITORINFO) };
    if (GetMonitorInfoW(MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTONEAREST), &monitor)) work = monitor.rcWork;
    wchar_t message[512];
    _snwprintf_s(message, 512, _TRUNCATE, L"{\"kind\":\"window-state\",\"maximized\":%s,\"width\":%ld,\"height\":%ld,\"outerWidth\":%ld,\"outerHeight\":%ld,\"workWidth\":%ld,\"workHeight\":%ld}",
        IsZoomed(g_hwnd) ? L"true" : L"false", client.right, client.bottom, outer.right-outer.left, outer.bottom-outer.top, work.right-work.left, work.bottom-work.top);
    g_web->PostWebMessageAsJson(message);
}
void resize() {
    if (!g_ctrl) { if(g_hwnd)ss_frame_layout(g_hwnd); return; }
    RECT rc;
    GetClientRect(g_hwnd, &rc);
    g_ctrl->put_Bounds(rc);
    ss_frame_layout(g_hwnd);
}

std::string to_u8(const wchar_t* w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return std::string();
    std::string s(static_cast<size_t>(n), 0);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr);
    s.resize(static_cast<size_t>(n - 1));
    return s;
}

std::wstring to_w(const char* a) {
    int n = MultiByteToWideChar(CP_UTF8, 0, a, -1, nullptr, 0);
    if (n <= 1) return std::wstring();
    std::wstring s(static_cast<size_t>(n), 0);
    MultiByteToWideChar(CP_UTF8, 0, a, -1, &s[0], n);
    s.resize(static_cast<size_t>(n - 1));
    return s;
}


constexpr UINT INFO_READY = WM_APP + 72;
volatile LONG g_info_pending = 0, g_window_generation = 0;
struct InfoTask { HWND owner; LONG generation; std::string request; std::wstring response; };
std::wstring info_envelope(const std::string& request, const char* reply) {
    Json json; long long rid = 0;
    if (json_parse(&json, request.c_str(), static_cast<int>(request.size())) > 0) {
        rid = json_int(&json, json_get(&json, json_root(&json), "rid"), 0); json_free(&json);
    }
    return to_w(("{\"rid\":" + std::to_string(rid) + ",\"reply\":" + reply + "}").c_str());
}
DWORD WINAPI load_game_info(LPVOID parameter) {
    std::unique_ptr<InfoTask> task(static_cast<InfoTask*>(parameter));
    SB result; sb_init(&result);
    api_dispatch(task->request.c_str(), static_cast<int>(task->request.size()), &result);
    task->response = info_envelope(task->request, result.ok && result.buf ? result.buf : "{\"ok\":false}");
    sb_free(&result);
    if (PostMessageW(task->owner, INFO_READY, 0, reinterpret_cast<LPARAM>(task.get()))) task.release();
    InterlockedDecrement(&g_info_pending);
    return 0;
}

HRESULT on_message(ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) {
    LPWSTR raw = nullptr;
    if (FAILED(args->get_WebMessageAsJson(&raw)) || !raw) return S_OK;

    std::string request = to_u8(raw);
    CoTaskMemFree(raw);
    if (request.empty()) return S_OK;
    LPWSTR source = nullptr;
    if (FAILED(args->get_Source(&source)) || !source) return S_OK;
    std::wstring origin(source);
    CoTaskMemFree(source);
    if (origin.compare(0, 18, L"https://app.local/") != 0) return S_OK;
    // Requests include the API token; never write it to the log.

    // Handle window control commands directly (no token needed)
    std::string cmd;
    {
        size_t at = request.find("\"cmd\"");
        if (at != std::string::npos) {
            size_t colon = request.find(':', at);
            if (colon != std::string::npos) {
                size_t i = colon + 1;
                while (i < request.size() && (request[i] == ' ' || request[i] == '"')) i++;
                while (i < request.size() && (isalpha(static_cast<unsigned char>(request[i])) || request[i] == '-')) {
                    cmd.push_back(request[i++]);
                }
            }
        }
    }
    if (cmd == "window-scale") {Json j;if(json_parse(&j,request.c_str(),(int)request.size())>0){int scale=(int)json_int(&j,json_get(&j,json_root(&j),"scale"),100);if(g_ctrl&&(scale==100||scale==110||scale==125)){g_ctrl->put_ZoomFactor(scale/100.0);resize();}json_free(&j);}return S_OK;}
    if (cmd == "status-listener-ready") { g_status_listener = true; publish_game_status(); return S_OK; }
    if (cmd == "window-state") { publish_window_state(); return S_OK; }
    if (cmd == "window-minimize") { webui_minimize(); 
        std::string reply = "{\"ok\":true}";
        std::string envelope = reply;
        size_t rid_at = request.find("\"rid\"");
        if (rid_at != std::string::npos) {
            size_t colon = request.find(':', rid_at);
            if (colon != std::string::npos) {
                size_t i = colon + 1;
                while (i < request.size() && (request[i] == ' ' || request[i] == '"')) i++;
                std::string rid_str;
                while (i < request.size() && isdigit(static_cast<unsigned char>(request[i]))) {
                    rid_str.push_back(request[i++]);
                }
                if (!rid_str.empty()) {
                    envelope = std::string("{\"rid\":") + rid_str + ",\"reply\":" + reply + "}";
                }
            }
        }
        std::wstring wenv = to_w(envelope.c_str());
        if (g_web) g_web->PostWebMessageAsJson(wenv.c_str());
        return S_OK;
    }
    if (cmd == "window-maximize") { webui_maximize();
        std::string reply = "{\"ok\":true}";
        std::string envelope = reply;
        size_t rid_at = request.find("\"rid\"");
        if (rid_at != std::string::npos) {
            size_t colon = request.find(':', rid_at);
            if (colon != std::string::npos) {
                size_t i = colon + 1;
                while (i < request.size() && (request[i] == ' ' || request[i] == '"')) i++;
                std::string rid_str;
                while (i < request.size() && isdigit(static_cast<unsigned char>(request[i]))) {
                    rid_str.push_back(request[i++]);
                }
                if (!rid_str.empty()) {
                    envelope = std::string("{\"rid\":") + rid_str + ",\"reply\":" + reply + "}";
                }
            }
        }
        std::wstring wenv = to_w(envelope.c_str());
        if (g_web) g_web->PostWebMessageAsJson(wenv.c_str());
        return S_OK;
    }
    if (cmd == "window-close") { webui_close();
        return S_OK;
    }
    if (cmd == "window-start-drag") { webui_start_drag();
        std::string reply = "{\"ok\":true}";
        std::string envelope = reply;
        size_t rid_at = request.find("\"rid\"");
        if (rid_at != std::string::npos) {
            size_t colon = request.find(':', rid_at);
            if (colon != std::string::npos) {
                size_t i = colon + 1;
                while (i < request.size() && (request[i] == ' ' || request[i] == '"')) i++;
                std::string rid_str;
                while (i < request.size() && isdigit(static_cast<unsigned char>(request[i]))) {
                    rid_str.push_back(request[i++]);
                }
                if (!rid_str.empty()) {
                    envelope = std::string("{\"rid\":") + rid_str + ",\"reply\":" + reply + "}";
                }
            }
        }
        std::wstring wenv = to_w(envelope.c_str());
        if (g_web) g_web->PostWebMessageAsJson(wenv.c_str());
        return S_OK;
    }

    if (cmd != "pick-folder" && cmd != "pick-file") {
        if (InterlockedIncrement(&g_info_pending) <= 16) {
            auto task = std::make_unique<InfoTask>();
            task->owner = g_hwnd; task->generation = g_window_generation; task->request = request;
            HANDLE thread = CreateThread(nullptr, 0, load_game_info, task.get(), 0, nullptr);
            if (thread) { task.release(); CloseHandle(thread); return S_OK; }
        }
        InterlockedDecrement(&g_info_pending);
        if (g_web) g_web->PostWebMessageAsJson(info_envelope(request, "{\"ok\":false,\"error\":\"Aguarde e tente novamente.\"}").c_str());
        return S_OK;
    }
    SB sb;
    sb_init(&sb);
    api_dispatch(request.c_str(), static_cast<int>(request.size()), &sb);
    std::string reply = (sb.ok && sb.buf) ? sb.buf : "{\"ok\":false,\"error\":\"dispatch failed\"}";
    sb_free(&sb);

    /* The page may run several calls at once, so every reply carries the
     * caller's request id. Clients that do not send one get the raw reply. */
    std::string rid;
    {
        size_t at = request.find("\"rid\"");
        if (at != std::string::npos) {
            size_t colon = request.find(':', at);
            if (colon != std::string::npos) {
                size_t i = colon + 1;
                while (i < request.size() && (request[i] == ' ' || request[i] == '"')) i++;
                while (i < request.size() && isdigit(static_cast<unsigned char>(request[i]))) {
                    rid.push_back(request[i++]);
                }
            }
        }
    }

    std::string envelope = rid.empty()
        ? reply
        : std::string("{\"rid\":") + rid + ",\"reply\":" + reply + "}";

    LOGI("webui: rid=%s reply %.160s", rid.empty() ? "-" : rid.c_str(), envelope.c_str());
    if (g_web) g_web->PostWebMessageAsJson(to_w(envelope.c_str()).c_str());
    return S_OK;
}

LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case SHOW_GAME_STATUS: publish_game_status(); return 0;
        case INFO_READY: {
            std::unique_ptr<InfoTask> task(reinterpret_cast<InfoTask*>(l));
            if (task->generation == g_window_generation && g_web) g_web->PostWebMessageAsJson(task->response.c_str());
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_TIMER: if(w==BOOT_TIMER){if(g_created)KillTimer(h,BOOT_TIMER);else InvalidateRect(h,nullptr,FALSE);return 0;}break;
        case WM_PAINT: {
            PAINTSTRUCT paint; RECT rect;
            HDC target=BeginPaint(h,&paint);GetClientRect(h,&rect);
            HDC dc=CreateCompatibleDC(target);HBITMAP bitmap=CreateCompatibleBitmap(target,max(1L,rect.right),max(1L,rect.bottom));HGDIOBJ old=SelectObject(dc,bitmap);
            HBRUSH background=CreateSolidBrush(RGB(9,10,15));FillRect(dc,&rect,background);DeleteObject(background);
            if(!g_created){
                UINT scale=GetDpiForWindow(h);int size=MulDiv(88,scale,96),caption=MulDiv(32,scale,96);
                if(!g_boot_icon)g_boot_icon=reinterpret_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1),IMAGE_ICON,size,size,LR_SHARED));
                ULONGLONG elapsed=GetTickCount64()-g_boot_started;Preferences p=preferences_get();BOOL system=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&system,0);bool reduced=p.motion==1||(p.motion==2&&!system);
                float phase=(elapsed%4200)/4200.f,turn=phase<.45f?phase/.45f:1.f;turn=turn*turn*(3.f-2.f*turn);
                float angle=reduced?0.f:turn*6.283185307f;
                if(g_boot_icon)boot_draw_logo(dc,(g_root+L"\\brand-mark.png").c_str(),g_boot_icon,(rect.right-size)/2,(rect.bottom+caption-size)/2,size,angle);
                int spinner=MulDiv(20,scale,96);boot_draw_spinner(dc,(rect.right-spinner)/2,(rect.bottom+caption)/2+MulDiv(64,scale,96),spinner,reduced?-90.f:(elapsed%1000)*.36f-90.f);
            }
            BitBlt(target,0,0,rect.right,rect.bottom,dc,0,0,SRCCOPY);SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);EndPaint(h,&paint);return 0;
        }

        case WM_NCCALCSIZE:
            if (w) return 0; // Full client area: no native gray resize/title strip.
            break;
        case WM_GETMINMAXINFO: {
            auto mm = reinterpret_cast<MINMAXINFO*>(l);
            MONITORINFO monitor = { sizeof(MONITORINFO) };
            if (GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &monitor)) {
                mm->ptMaxPosition.x = monitor.rcWork.left - monitor.rcMonitor.left;
                mm->ptMaxPosition.y = monitor.rcWork.top - monitor.rcMonitor.top;
                mm->ptMaxSize.x = monitor.rcWork.right - monitor.rcWork.left;
                mm->ptMaxSize.y = monitor.rcWork.bottom - monitor.rcWork.top;
            }
            mm->ptMinTrackSize.x = MulDiv(640,GetDpiForWindow(h),96); mm->ptMinTrackSize.y = MulDiv(420,GetDpiForWindow(h),96);
            return 0;
        }
        case WM_NCHITTEST: {
            if (IsZoomed(h)) break;
            RECT rect; GetWindowRect(h, &rect);
            int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l);
            int border = MulDiv(6, GetDpiForWindow(h), 96);
            bool left = x < rect.left + border, right = x >= rect.right - border;
            bool top = y < rect.top + border, bottom = y >= rect.bottom - border;
            if (top && left) return HTTOPLEFT;
            if (top && right) return HTTOPRIGHT;
            if (bottom && left) return HTBOTTOMLEFT;
            if (bottom && right) return HTBOTTOMRIGHT;
            if (left) return HTLEFT; if (right) return HTRIGHT;
            if (top) return HTTOP; if (bottom) return HTBOTTOM;
            break;
        }
        case WM_NCLBUTTONDBLCLK:
            if (w == HTCAPTION) { webui_maximize(); return 0; }
            break;
        case WM_SHOWWINDOW:
            if(g_ctrl&&g_created)g_ctrl->put_IsVisible(w?TRUE:FALSE);
            break;
        case WM_SIZE:
            resize(); publish_window_state();
            return 0;
        case WM_CLOSE:
            if(preferences_get().close_exits){app_request_exit();DestroyWindow(h);}else ShowWindow(h,SW_HIDE);
            return 0;
        case WM_DESTROY: {
            MSG pending;
            while (PeekMessageW(&pending, h, INFO_READY, INFO_READY, PM_REMOVE)) delete reinterpret_cast<InfoTask*>(pending.lParam);
        }
            g_hwnd = nullptr;
            g_created = false;
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

void init_webview(HWND hwnd) {
    InterlockedIncrement(&g_window_generation);
    g_hwnd = hwnd;

    wchar_t exe[MAX_PATH] = { 0 };
    GetModuleFileNameW(nullptr, exe, MAX_PATH);

    auto env_handler = Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
        [](HRESULT hr, ICoreWebView2Environment* env) -> HRESULT {
            if (FAILED(hr) || !env) {
                g_failed = true;
                MessageBoxW(g_hwnd,
                            L"WebView2 runtime nao encontrado.\n\n"
                            L"Instale o 'Microsoft Edge WebView2 Runtime' e tente de novo.",
                            L"SaveSync", MB_OK | MB_ICONERROR);
                return S_OK;
            }

            env->CreateCoreWebView2Controller(g_hwnd,
                Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                    [](HRESULT c_hr, ICoreWebView2Controller* controller) -> HRESULT {
                        if (FAILED(c_hr) || !controller) {
                            g_failed = true;
                            return S_OK;
                        }
                        g_ctrl = controller;
                        g_ctrl->put_IsVisible(FALSE);
                        ComPtr<ICoreWebView2Controller2> backgroundController;
                        if (SUCCEEDED(g_ctrl.As(&backgroundController))) {
                            COREWEBVIEW2_COLOR transparent = {255, 9, 10, 15};
                            backgroundController->put_DefaultBackgroundColor(transparent);
                        }
                        g_ctrl->get_CoreWebView2(&g_web);

                        if (g_web) {
                            ComPtr<ICoreWebView2Settings> settings;
                            if (SUCCEEDED(g_web->get_Settings(&settings)) && settings) {
                                settings->put_IsStatusBarEnabled(FALSE);
                                settings->put_AreDefaultContextMenusEnabled(FALSE);
                                settings->put_IsZoomControlEnabled(FALSE);
                            }

                            ComPtr<ICoreWebView2_3> wv3;
                            if (SUCCEEDED(g_web.As(&wv3)) && wv3) {
                                wv3->SetVirtualHostNameToFolderMapping(
                                    L"app.local", g_root.c_str(),
                                    COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_ALLOW);
                                /* local artwork cache: any <id>.jpg/png/webp the
                                   user drops here is served to the UI */
                                if (!g_artroot.empty()) {
                                    wv3->SetVirtualHostNameToFolderMapping(
                                        L"art.local", g_artroot.c_str(),
                                        COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_ALLOW);
                                }
                            }

                            EventRegistrationToken readyToken;
                            g_web->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>([](ICoreWebView2*,ICoreWebView2NavigationCompletedEventArgs*)->HRESULT{if(g_ctrl&&g_hwnd){g_created=true;KillTimer(g_hwnd,BOOT_TIMER);g_ctrl->put_IsVisible(TRUE);resize();}return S_OK;}).Get(),&readyToken);
                            EventRegistrationToken token;
                            g_web->add_WebMessageReceived(
                                Callback<ICoreWebView2WebMessageReceivedEventHandler>(on_message).Get(),
                                &token);

                            /* hand the page the same token the named pipe expects,
                               so a random local process still cannot drive us */
                            {
                                char tok[128];
                                api_token(tok, sizeof(tok));
                                std::wstring script = L"if (location.origin === 'https://app.local') window.__SS_TOKEN__='" + to_w(tok) + L"';";
                                g_web->AddScriptToExecuteOnDocumentCreated(script.c_str(), nullptr);
                            }

                            {
                                // inject window control helpers
                                std::wstring script = L"window.__SS_MINIMIZE__=function(){window.chrome.webview.postMessage({cmd:'window-minimize'});};"
                                    L"window.__SS_MAXIMIZE__=function(){window.chrome.webview.postMessage({cmd:'window-maximize'});};"
                                    L"window.__SS_CLOSE__=function(){window.chrome.webview.postMessage({cmd:'window-close'});};"
                                    L"window.__SS_DRAG__=function(){window.chrome.webview.postMessage({cmd:'window-start-drag'});};";
                                g_web->AddScriptToExecuteOnDocumentCreated(script.c_str(), nullptr);
                            }
                            {
                                // cache-buster: WebView2 keeps the virtual host in its
                                // HTTP cache, so a rebuilt UI would otherwise stay stale
                                wchar_t url[128];
                                _snwprintf_s(url, 128, _TRUNCATE, L"https://app.local/index.html?t=%llu",
                                             (unsigned long long)GetTickCount64());
                                g_web->Navigate(url);
                            }
                        }

                        resize();
                        // The native loading screen stays visible until navigation completes.
                        return S_OK;
                    }).Get());
            return S_OK;
        });

    CreateCoreWebView2EnvironmentWithOptions(nullptr, g_userdata.c_str(), nullptr, env_handler.Get());
}

DWORD WINAPI ui_thread(LPVOID) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    WNDCLASSEXW wc = { 0 };
    wc.cbSize = sizeof(wc);
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"SaveSyncWebUI";
    wc.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
    RegisterClassExW(&wc);

    RECT initial_work=ss_initial_window_work_area();
    RECT initial = ss_initial_window_bounds(initial_work,GetDpiForSystem());
    HWND hwnd = CreateWindowExW(WS_EX_APPWINDOW, L"SaveSyncWebUI", L"SaveSync",
                                WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU,
                                initial.left, initial.top, initial.right-initial.left, initial.bottom-initial.top,
                                nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!hwnd) { InterlockedExchange(&g_starting, 0); CoUninitialize(); return 0; }

    /* dark title bar so the frame matches the UI */
    {
        const DWORD corners = 2; // DWMWCP_ROUND, Windows 11; older Windows simply ignore it.
        DwmSetWindowAttribute(hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &corners, sizeof(corners));
        BOOL dark = TRUE;
        DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
    }

    initial=ss_initial_window_bounds(initial_work,GetDpiForWindow(hwnd));
    SetWindowPos(hwnd,nullptr,initial.left,initial.top,initial.right-initial.left,initial.bottom-initial.top,SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
    ss_frame_create(hwnd);
    g_boot_started=GetTickCount64();SetTimer(hwnd,BOOT_TIMER,33,nullptr);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    init_webview(hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_web) g_web.Reset();
    if (g_ctrl) { g_ctrl->Close(); g_ctrl.Reset(); }
    CoUninitialize();
    InterlockedExchange(&g_starting, 0);
    return 0;
}

} // namespace

extern "C" int webui_show(const wchar_t* webroot) {
    if (!webroot || !webroot[0]) return 0;
    std::wstring index = std::wstring(webroot) + L"\\index.html";
    if (GetFileAttributesW(index.c_str()) == INVALID_FILE_ATTRIBUTES) return 0;
    LPWSTR version = nullptr;
    HRESULT runtime_hr = GetAvailableCoreWebView2BrowserVersionString(nullptr, &version);
    if (version) CoTaskMemFree(version);
    if (FAILED(runtime_hr)) return 0;

    if (g_hwnd) {
        ShowWindow(g_hwnd,IsIconic(g_hwnd)?SW_RESTORE:SW_SHOW);
        SetForegroundWindow(g_hwnd);
        return 1;
    }

    if (InterlockedCompareExchange(&g_starting, 1, 0) != 0) return 1;
    g_failed = false;
    g_status_listener = false;
    g_root = webroot;

    {
        wchar_t dir[MAX_PATH] = { 0 };
        DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", dir, MAX_PATH);
        g_userdata = (n > 0) ? std::wstring(dir) + L"\\SaveSync\\webview2" : std::wstring(L"webview2");
        g_artroot = (n > 0) ? std::wstring(dir) + L"\\SaveSync\\artwork" : std::wstring(L"artwork");
        CreateDirectoryW(g_artroot.c_str(), nullptr);
    }

    HANDLE th = CreateThread(nullptr, 0, ui_thread, nullptr, 0, nullptr);
    if (!th) { InterlockedExchange(&g_starting, 0); return 0; }
    CloseHandle(th);
    return 1;
}

extern "C" void webui_request_status(void) {
    InterlockedExchange(&g_status_pending, 1);
    if (g_hwnd) PostMessageW(g_hwnd, SHOW_GAME_STATUS, 0, 0);
}
extern "C" void webui_hide(void) {
    if (g_hwnd) ShowWindow(g_hwnd, SW_HIDE);
}

extern "C" void webui_minimize(void) {
    if (g_hwnd) ShowWindow(g_hwnd, SW_MINIMIZE);
}

extern "C" void webui_maximize(void) {
    if (g_hwnd) {
        if (IsZoomed(g_hwnd)) ShowWindow(g_hwnd, SW_RESTORE);
        else ShowWindow(g_hwnd, SW_MAXIMIZE);
    }
}

extern "C" void webui_close(void) {
    if (preferences_get().close_exits)app_request_exit();
    if(g_hwnd){if(preferences_get().close_exits)DestroyWindow(g_hwnd);else ShowWindow(g_hwnd,SW_HIDE);}
}

extern "C" void webui_start_drag(void) {
    if (g_hwnd) {
        ReleaseCapture();
        SendMessageW(g_hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
    }
}

extern "C" int webui_is_open(void) {
    return g_hwnd && IsWindowVisible(g_hwnd);
}

extern "C" int webui_pick_path(int folders, wchar_t* out, int cch) {
    static volatile LONG picking = 0;
    if (!out || cch < 1 || !g_hwnd || !IsWindow(g_hwnd)) return -1;
    if (InterlockedCompareExchange(&picking, 1, 0) != 0) return -1;
    out[0] = 0;
    HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    int result = -1;
    if (SUCCEEDED(init)) {
        {
            ComPtr<IFileOpenDialog> dialog;
            HRESULT hr = CoCreateInstance(__uuidof(FileOpenDialog), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog));
            if (SUCCEEDED(hr)) {
                DWORD options = 0;
                hr = dialog->GetOptions(&options);
                if (SUCCEEDED(hr)) hr = dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | ((folders==1||folders==2) ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST));
                if ((folders==0||folders==3||folders==4) && SUCCEEDED(hr)) {
                    const COMDLG_FILTERSPEC filter[] = {{folders==4?L"Backup de saves (*.zip)":folders==3?L"Credencial Google (*.json)":L"Executáveis (*.exe)",folders==4?L"*.zip":folders==3?L"*.json":L"*.exe"}};
                    hr = dialog->SetFileTypes(1, filter);
                }
                dialog->SetTitle(folders==4?L"Selecionar ZIP de saves para importar":folders==3?L"Selecionar credencial Google para computador":folders == 2 ? L"Selecionar pasta de instalação do jogo" : folders ? L"Selecionar pasta de saves" : L"Selecionar executável do jogo");
                if (SUCCEEDED(hr)) hr = dialog->Show(g_hwnd);
                if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) result = 0;
                else if (SUCCEEDED(hr)) {
                    ComPtr<IShellItem> item;
                    if (SUCCEEDED(dialog->GetResult(&item))) {
                        PWSTR value = nullptr;
                        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &value))) {
                            if (wcslen(value) < static_cast<size_t>(cch)) { wcscpy_s(out, cch, value); result = 1; }
                            CoTaskMemFree(value);
                        }
                    }
                }
            }
        }
        CoUninitialize();
    }
    InterlockedExchange(&picking, 0);
    return result;
}
