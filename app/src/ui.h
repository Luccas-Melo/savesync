/* ui: native window with the game list. Plain Win32 + comctl32, no framework. */
#pragma once
#ifndef SS_UI_H
#define SS_UI_H

void ui_init(void);      /* call once before the message loop */
void ui_show(void);
void ui_hide(void);
void ui_refresh(void);
int  ui_is_open(void);

#endif
