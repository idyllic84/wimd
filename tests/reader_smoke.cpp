#include "reader.h"
#include "navigation.h"
#include <richedit.h>
#include <richole.h>

namespace {
bool click(HWND window, HWND view, wchar_t* label, unsigned index) {
    SendMessageW(view, EM_SETSEL, 0, 0);
    if (!findText(view, label, true, false) || !findText(view, label, false, false)) return false;
    CHARRANGE link{};
    SendMessageW(view, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&link));
    if (linkIndex(view, link.cpMin, link.cpMax) != static_cast<int>(index)) return false;
    SendMessageW(view, EM_SETSEL, 0, 0);
    SendMessageW(view, WM_VSCROLL, SB_TOP, 0);
    POINTL point{};
    SendMessageW(view, EM_POSFROMCHAR, reinterpret_cast<WPARAM>(&point), link.cpMin + 1);
    LPARAM at = MAKELPARAM(point.x + 1, point.y + 3);
    SendMessageW(view, WM_MOUSEMOVE, 0, at);
    SendMessageW(view, WM_LBUTTONDOWN, MK_LBUTTON, at);
    SendMessageW(view, WM_LBUTTONUP, 0, at);
    MSG event{};
    if (!PeekMessageW(&event, window, FollowLink, FollowLink, PM_REMOVE) || event.wParam != index)
        return false;
    DispatchMessageW(&event);
    return true;
}

int check(HWND window, HWND view, const RtfDocument& document) {
    if (!(GetWindowLongPtrW(view, GWL_STYLE) & ES_READONLY)) return 2;
    wchar_t cell[] = L"RichEdit";
    if (!findText(view, cell, true, true)) return 3;
    PARAFORMAT2 format{};
    format.cbSize = sizeof(format);
    SendMessageW(view, EM_GETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&format));
    if (!(format.wEffects & PFE_TABLE)) return 4;

    CHARRANGE selected{};
    SendMessageW(view, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selected));
    const int dpi = GetDpiForWindow(view);
    SendMessageW(window, WM_SIZE, SIZE_RESTORED, MAKELPARAM(MulDiv(1440, dpi, 96), 740));
    HMENU layout = GetSubMenu(GetMenu(window), 2);
    LONG previous = 0;
    for (auto mode : {Narrow, Standard, Wide, FullWidth}) {
        HWND button = GetDlgItem(window, mode);
        if (!button) return 27;
        SendMessageW(button, BM_CLICK, 0, 0);
        if (!(GetMenuState(layout, mode, MF_BYCOMMAND) & MF_CHECKED)) return 25;
        RECT page{};
        SendMessageW(view, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&page));
        if (page.right - page.left <= previous) return 21;
        previous = page.right - page.left;
    }
    SendDlgItemMessageW(window, ToggleDark, BM_CLICK, 0, 0);
    wchar_t theme[32]{};
    GetDlgItemTextW(window, ToggleDark, theme, 32);
    if (std::wstring_view(theme) != L"切换浅色") return 28;
    if (!(GetMenuState(layout, ToggleDark, MF_BYCOMMAND) & MF_CHECKED)) return 26;
    if (document.bytes.find("\\red225\\green231\\blue240;") == std::string::npos) return 22;
    CHARRANGE restored{};
    SendMessageW(view, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&restored));
    if (selected.cpMin != restored.cpMin || selected.cpMax != restored.cpMax) return 23;

    SendMessageW(window, WM_COMMAND, ToggleDark, 0);
    GetDlgItemTextW(window, ToggleDark, theme, 32);
    if (std::wstring_view(theme) != L"切换深色") return 29;
    SendMessageW(window, WM_SIZE, SIZE_RESTORED, MAKELPARAM(MulDiv(310, dpi, 96), 480));
    RECT widthButton{}, themeButton{};
    GetWindowRect(GetDlgItem(window, FullWidth), &widthButton);
    GetWindowRect(GetDlgItem(window, ToggleDark), &themeButton);
    if (widthButton.right > themeButton.left) return 30;
    if (document.bytes.find("\\red32\\green42\\blue55;") == std::string::npos) return 24;
    SendMessageW(window, WM_SIZE, SIZE_RESTORED, MAKELPARAM(960, 740));
    SendMessageW(window, WM_COMMAND, Standard, 0);

    IRichEditOle* ole = nullptr;
    if (!SendMessageW(view, EM_GETOLEINTERFACE, 0, reinterpret_cast<LPARAM>(&ole))) return 5;
    auto images = ole->GetObjectCount();
    ole->Release();
    if (images != EXPECTED_DIAGRAMS) return 6;
    if (GetMenuItemCount(GetSubMenu(GetMenu(window), 0)) != 4) return 7;
    if (document.links.size() != 5 || document.headings.size() < 4) return 8;
    const auto relative = resolveLink(L"sample.md", "other%20file.md#%E4%B8%AD%E6%96%87");
    if (!relative || relative->file.filename() != L"other file.md" || relative->fragment != L"中文" ||
        resolveLink(L"sample.md", "file:///other.md") || resolveLink(L"sample.md", "example.exe")) return 9;

    const auto code = headingPosition(view, document.headings, L"code");
    if (code <= 0 || headingPosition(view, document.headings, L"wimd-markdown-阅读器") != 0) return 10;
    wchar_t jump[] = L"跳到代码";
    if (!click(window, view, jump, 0)) return 11;
    CHARRANGE position{};
    SendMessageW(view, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&position));
    if (position.cpMin != code || SendMessageW(view, EM_GETFIRSTVISIBLELINE, 0, 0) <= 0) return 12;
    const auto disabled = [window](UINT command) {
        return GetMenuState(GetSubMenu(GetMenu(window), 1), command, MF_BYCOMMAND) & MF_GRAYED;
    };
    SendMessageW(window, WM_COMMAND, Back, 0);
    if (disabled(Forward) || !disabled(Back)) return 13;
    SendMessageW(window, WM_COMMAND, Forward, 0);
    if (!disabled(Forward) || disabled(Back)) return 14;
    wchar_t readme[] = L"阅读说明";
    if (!click(window, view, readme, 1)) return 15;
    wchar_t title[256]{};
    GetWindowTextW(window, title, 256);
    if (std::wstring_view(title).find(L"README.md") == std::wstring_view::npos) return 16;
    SendMessageW(window, WM_COMMAND, Back, 0);
    std::wstring text(GetWindowTextLengthW(view) + 1, L'\0');
    GetWindowTextW(view, text.data(), static_cast<int>(text.size()));
    if (EXPECTED_DIAGRAMS == 0 && text.find(L"flowchart LR") == text.npos) return 17;
    if (text.find(L"Input → Process ⇒ Output") == text.npos ||
        text.find(L"α ≤ β · ∞ · Ω") == text.npos) return 19;
    if (text.find(L"原文示例：$\\rightarrow$ · $\\frac{1}{2}$ · $\\unknown$ · $5 and $10") == text.npos ||
        text.find(L"// $\\rightarrow$") == text.npos) return 20;
    return text.find(L"Markdown 阅读器") != text.npos &&
           text.find(L"**粗体") == text.npos &&
           text.find(L"{\\b literal} & Unicode: 你好 🌍") != text.npos &&
           text.find(L"A|B") != text.npos &&
           text.find(L"First\r") != text.npos && text.find(L"2.\tSecond") != text.npos ? 0 : 18;
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    return runReader(instance, SW_HIDE, check);
}
