#include "reading_bar.h"
#include "reader.h"
#include "palette.h"
#include <algorithm>

namespace readingBar {
namespace {
HFONT font;
int dpi;
int px(int value) { return MulDiv(value, dpi, 96); }

void label(HDC dc, const wchar_t* text, RECT rect, COLORREF color) {
    auto old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &rect, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
    SelectObject(dc, old);
}

void fill(HDC dc, const RECT& rect, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}
}

bool create(HWND owner) {
    dpi = GetDpiForWindow(owner);
    NONCLIENTMETRICSW metrics{sizeof(metrics)};
    if (!SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi))
        return false;
    font = CreateFontIndirectW(&metrics.lfMenuFont);
    if (!font) return false;
    const wchar_t* names[] = {L"窄栏", L"标准", L"宽栏", L"铺满窗口", L"切换深色"};
    for (UINT id = Narrow; id <= ToggleDark; ++id) {
        HWND button = CreateWindowExW(0, L"BUTTON", names[id - Narrow],
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, owner,
            reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
        if (!button) return false;
    }
    return true;
}

int layout(HWND owner, int width) {
    int x = width >= px(480) ? px(92) : px(8);
    int step = std::clamp((width - x - px(92)) / 5, px(38), px(56));
    for (UINT id = Narrow; id <= FullWidth; ++id) {
        const int size = id == FullWidth ? step * 2 : step;
        MoveWindow(GetDlgItem(owner, id), x, px(6), size - px(2), px(28), TRUE);
        x += size;
    }
    MoveWindow(GetDlgItem(owner, ToggleDark), width - px(88), px(6), px(80), px(28), TRUE);
    InvalidateRect(owner, nullptr, FALSE);
    return px(40);
}

void refresh(HWND owner, bool dark) {
    SetDlgItemTextW(owner, ToggleDark, dark ? L"切换浅色" : L"切换深色");
    for (UINT id = Narrow; id <= ToggleDark; ++id)
        InvalidateRect(GetDlgItem(owner, id), nullptr, FALSE);
    InvalidateRect(owner, nullptr, FALSE);
}

void paint(HWND owner, HDC dc, bool dark) {
    RECT bar{};
    GetClientRect(owner, &bar);
    bar.bottom = px(40);
    const auto& colors = palette(dark);
    fill(dc, bar, colors.background);
    RECT border{0, bar.bottom - 1, bar.right, bar.bottom};
    fill(dc, border, colors.colors[3]);
    if (bar.right >= px(480))
        label(dc, L"正文宽度", RECT{px(8), 0, px(88), bar.bottom}, colors.colors[2]);
}

void drawButton(const DRAWITEMSTRUCT& item, UINT widthMode, bool dark) {
    const int state = SaveDC(item.hDC);
    const auto& colors = palette(dark);
    const bool active = item.CtlID == widthMode;
    const COLORREF bg = active ? colors.colors[1] : colors.colors[5];
    const COLORREF fg = active ? colors.background : colors.colors[0];
    fill(item.hDC, item.rcItem, colors.background);
    SelectObject(item.hDC, GetStockObject(DC_BRUSH));
    SelectObject(item.hDC, GetStockObject(NULL_PEN));
    SetDCBrushColor(item.hDC, item.itemState & ODS_SELECTED ? colors.colors[4] : bg);
    RoundRect(item.hDC, 0, 0, item.rcItem.right, item.rcItem.bottom, px(9), px(9));
    wchar_t text[32]{};
    GetWindowTextW(item.hwndItem, text, 32);
    label(item.hDC, text, item.rcItem, fg);
    RestoreDC(item.hDC, state);
}

void destroy() {
    if (font) DeleteObject(font);
    font = nullptr;
}
}
