#pragma once
#include <windows.h>
/* Explicit work-area placement also handles monitors with negative origins. */
static RECT ss_initial_window_bounds(RECT work,UINT dpi){RECT bounds;int available_w=work.right-work.left,available_h=work.bottom-work.top;int width=MulDiv(1440,dpi?dpi:96,96),height=MulDiv(900,dpi?dpi:96,96);int max_w=available_w*9/10,max_h=available_h*9/10;if(width>max_w)width=max_w;if(height>max_h)height=max_h;if(width<1)width=1;if(height<1)height=1;bounds.left=work.left+(available_w-width)/2;bounds.top=work.top+(available_h-height)/2;bounds.right=bounds.left+width;bounds.bottom=bounds.top+height;return bounds;}
static RECT ss_initial_window_work_area(void){POINT cursor={0};MONITORINFO monitor={sizeof(MONITORINFO)};RECT work={0,0,1280,800};GetCursorPos(&cursor);if(GetMonitorInfoW(MonitorFromPoint(cursor,MONITOR_DEFAULTTONEAREST),&monitor))work=monitor.rcWork;else SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);return work;}

static RECT ss_initial_window_at_cursor(UINT dpi){return ss_initial_window_bounds(ss_initial_window_work_area(),dpi);}
