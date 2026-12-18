#pragma once
#include <windows.h>
UINT tray_menu_show(HWND owner);
int tray_menu_measure(MEASUREITEMSTRUCT* item);
int tray_menu_draw(DRAWITEMSTRUCT* item);
int tray_theme_save(const char* accent, int light, int contrast);

#ifdef __cplusplus
extern "C" {
#endif
void tray_draw_icon(HDC dc,UINT id,const RECT* rect,COLORREF color);
#ifdef __cplusplus
}
#endif
