#pragma once
#include "rtf.h"
#include <windows.h>

enum Command {
    Open = 1, Reload, Exit, Back, Forward, Find, Next, Previous,
    Narrow, Standard, Wide, FullWidth, ToggleDark, CopyText, SelectAllText
};
constexpr UINT FollowLink = WM_APP + 1;

using ReaderCheck = int (*)(HWND window, HWND view, const RtfDocument& document);
int runReader(HINSTANCE instance, int show, ReaderCheck check = nullptr);
bool findText(HWND view, wchar_t* query, bool down, bool matchCase);
