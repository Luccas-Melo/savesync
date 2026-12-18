#ifndef SAVESYNC_WINDOW_FRAME_H
#define SAVESYNC_WINDOW_FRAME_H
#include <windows.h>
#include <windowsx.h>
/* The WebView owns the full client rectangle. Native sibling grips keep the
   resize boundary reachable without adding a frame or shrinking the UI. */
static const int ss_grip_hits[]={HTTOPLEFT,HTTOP,HTTOPRIGHT,HTLEFT,HTRIGHT,HTBOTTOMLEFT,HTBOTTOM,HTBOTTOMRIGHT};
static LPCWSTR ss_grip_cursor(int hit){if(hit==HTTOPLEFT||hit==HTBOTTOMRIGHT)return IDC_SIZENWSE;if(hit==HTTOPRIGHT||hit==HTBOTTOMLEFT)return IDC_SIZENESW;if(hit==HTLEFT||hit==HTRIGHT)return IDC_SIZEWE;return IDC_SIZENS;}
static LRESULT CALLBACK ss_grip_proc(HWND h,UINT m,WPARAM w,LPARAM l){int hit=(int)GetWindowLongPtrW(h,GWLP_USERDATA);switch(m){case WM_NCCREATE:SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams);return TRUE;case WM_SETCURSOR:SetCursor(LoadCursorW(NULL,ss_grip_cursor(hit)));return TRUE;case WM_LBUTTONDOWN:{POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ClientToScreen(h,&p);ReleaseCapture();PostMessageW(GetParent(h),WM_NCLBUTTONDOWN,hit,MAKELPARAM(p.x,p.y));return 0;}case WM_ERASEBKGND:return 1;case WM_PAINT:{PAINTSTRUCT p;BeginPaint(h,&p);EndPaint(h,&p);return 0;}}return DefWindowProcW(h,m,w,l);}
static void ss_frame_layout(HWND owner){RECT r;int i,b,c,w,h;GetClientRect(owner,&r);w=r.right;h=r.bottom;b=MulDiv(6,GetDpiForWindow(owner),96);c=MulDiv(14,GetDpiForWindow(owner),96);int rects[8][4]={{0,0,c,c},{c,0,w-2*c,b},{w-c,0,c,c},{0,c,b,h-2*c},{w-b,c,b,h-2*c},{0,h-c,c,c},{c,h-b,w-2*c,b},{w-c,h-c,c,c}};for(i=0;i<8;i++){HWND grip=GetDlgItem(owner,8100+i);if(grip)SetWindowPos(grip,HWND_TOP,rects[i][0],rects[i][1],max(0,rects[i][2]),max(0,rects[i][3]),SWP_NOACTIVATE|(IsZoomed(owner)?SWP_HIDEWINDOW:SWP_SHOWWINDOW));}}
static void ss_frame_create(HWND owner){WNDCLASSEXW wc={sizeof(wc)};int i;wc.lpfnWndProc=ss_grip_proc;wc.hInstance=GetModuleHandleW(NULL);wc.lpszClassName=L"SaveSyncResizeGrip";RegisterClassExW(&wc);for(i=0;i<8;i++)CreateWindowExW(WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_NOPARENTNOTIFY,wc.lpszClassName,L"",WS_CHILD,0,0,0,0,owner,(HMENU)(INT_PTR)(8100+i),wc.hInstance,(void*)(INT_PTR)ss_grip_hits[i]);ss_frame_layout(owner);}
#endif
