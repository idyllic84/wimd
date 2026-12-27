#pragma once
#include <windows.h>

namespace readingBar {
bool create(HWND owner);
int layout(HWND owner, int width);
void refresh(HWND owner, bool dark);
void paint(HWND owner, HDC dc, bool dark);
void drawButton(const DRAWITEMSTRUCT& item, UINT widthMode, bool dark);
void destroy();
}
