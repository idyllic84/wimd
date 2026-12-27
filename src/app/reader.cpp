#include "reader.h"
#include "reading_bar.h"
#include "palette.h"
#include <dwmapi.h>
#include "resource.h"
#include "navigation.h"
#include <windows.h>
#include <commdlg.h>
#include <richedit.h>
#include "picture_storage.h"
#include <shellapi.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <vector>

namespace {
HWND window, view;
std::filesystem::path current;
bool checking;
RtfDocument document;
std::string markdown;
bool dark = false;
UINT widthMode = FullWidth;
constexpr int columnWidths[] = {640, 864, 1152, 0};
constexpr wchar_t settingsKey[] = L"Software\\wimd\\Reading";

void readPreferences() {
    if (checking) return;
    DWORD value = 0, size = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER, settingsKey, L"Dark", RRF_RT_REG_DWORD,
                     nullptr, &value, &size) == ERROR_SUCCESS) dark = value == 1;
    size = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER, settingsKey, L"Width", RRF_RT_REG_DWORD,
                     nullptr, &value, &size) == ERROR_SUCCESS && value < std::size(columnWidths))
        widthMode = Narrow + value;
}

void savePreference(const wchar_t* name, DWORD value) {
    if (!checking)
        RegSetKeyValueW(HKEY_CURRENT_USER, settingsKey, name, REG_DWORD, &value, sizeof(value));
}

int tableWidth = 0;
constexpr UINT_PTR ReflowTimer = 1;
PictureStorage pictures;
struct Location {
    std::filesystem::path path;
    LONG position;
};
std::vector<Location> backStack, forwardStack;
HWND findDialog;
UINT findMessage;
FINDREPLACEW findOptions{};
wchar_t query[512]{};

HMENU fileMenu() {
    HMENU bar = CreateMenu();
    HMENU file = CreatePopupMenu();
    AppendMenuW(file, MF_STRING, Open, L"打开(&O)…\tCtrl+O");
    AppendMenuW(file, MF_STRING | MF_GRAYED, Reload, L"重新加载(&R)\tF5");
    AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(file, MF_STRING, Exit, L"退出(&X)\tCtrl+W");
    AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(file), L"文件(&F)");
    HMENU read = CreatePopupMenu();
    AppendMenuW(read, MF_STRING | MF_GRAYED, Back, L"后退(&B)\tAlt+←");
    AppendMenuW(read, MF_STRING | MF_GRAYED, Forward, L"前进(&F)\tAlt+→");
    AppendMenuW(read, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(read, MF_STRING, Find, L"查找(&S)…\tCtrl+F");
    AppendMenuW(read, MF_STRING, Next, L"查找下一个(&N)\tF3");
    AppendMenuW(read, MF_STRING, Previous, L"查找上一个(&P)\tShift+F3");
    AppendMenuW(read, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(read, MF_STRING, CopyText, L"复制(&C)\tCtrl+C");
    AppendMenuW(read, MF_STRING, SelectAllText, L"全选(&A)\tCtrl+A");
    AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(read), L"阅读(&R)");
    HMENU layout = CreatePopupMenu();
    AppendMenuW(layout, MF_STRING, Narrow, L"窄栏\tCtrl+1");
    AppendMenuW(layout, MF_STRING, Standard, L"标准\tCtrl+2");
    AppendMenuW(layout, MF_STRING, Wide, L"宽栏\tCtrl+3");
    AppendMenuW(layout, MF_STRING, FullWidth, L"铺满窗口\tCtrl+4");
    CheckMenuRadioItem(layout, Narrow, FullWidth, widthMode, MF_BYCOMMAND);
    AppendMenuW(layout, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(layout, MF_STRING | (dark ? MF_CHECKED : 0), ToggleDark, L"深色背景(&D)\tCtrl+D");
    AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(layout), L"视图(&V)");
    return bar;
}

DWORD CALLBACK readChunk(DWORD_PTR cookie, LPBYTE buffer, LONG size, LONG* copied) {
    auto& bytes = *reinterpret_cast<std::string_view*>(cookie);
    *copied = static_cast<LONG>(std::min<size_t>(size, bytes.size()));
    memcpy(buffer, bytes.data(), *copied);
    bytes.remove_prefix(*copied);
    return 0;
}

bool error(const wchar_t* message) {
    if (!checking) MessageBoxW(window, message, L"wimd", MB_ICONERROR);
    return false;
}

void layoutPage() {
    RECT client{};
    GetClientRect(window, &client);
    const int dpi = GetDpiForWindow(window);
    const int padding = MulDiv(24, dpi, 96);
    const int top = readingBar::layout(window, client.right) + padding;
    const int width = MulDiv(columnWidths[widthMode - Narrow], dpi, 96);
    const int height = std::max(1, int(client.bottom) - top - padding);

    // The native non-client scrollbar belongs to the full-width window.
    // Keep vertical gutters outside it and clip out the two side gutters
    // so incremental RichEdit scrolling cannot leave text in the margins.
    SetWindowPos(view, nullptr, 0, top, client.right, height,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
    RECT body{};
    GetClientRect(view, &body);
    const int available = std::max(1, int(body.right) - 2 * padding);
    const int column = width ? std::min(available, width) : available;
    const int left = (body.right - column) / 2;
    RECT page{left, 0, left + column, body.bottom};
    SendMessageW(view, EM_SETRECTNP, 0, reinterpret_cast<LPARAM>(&page));

    HRGN visible = CreateRectRgnIndirect(&page);
    HRGN scrollbar = CreateRectRgn(body.right, 0, client.right, height);
    if (!visible || !scrollbar ||
        CombineRgn(visible, visible, scrollbar, RGN_OR) == ERROR ||
        !SetWindowRgn(view, visible, TRUE)) {
        if (visible) DeleteObject(visible);
    } // SetWindowRgn takes ownership on success.
    if (scrollbar) DeleteObject(scrollbar);
    RedrawWindow(view, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME);
    InvalidateRect(window, nullptr, FALSE);
}

void paintBackground(HWND hwnd) {
    const auto& colors = palette(dark);
    SendMessageW(view, EM_SETBKGNDCOLOR, 0, colors.background);
    if (current.empty()) {
        CHARFORMAT2W format{};
        format.cbSize = sizeof(format);
        format.dwMask = CFM_COLOR;
        format.crTextColor = colors.colors[0];
        SendMessageW(view, EM_SETCHARFORMAT, SCF_ALL, reinterpret_cast<LPARAM>(&format));
    }
    BOOL enabled = dark;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &enabled, sizeof(enabled));
}

int pageWidth() {
    RECT page{};
    SendMessageW(view, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&page));
    int width = MulDiv(page.right - page.left, 1440, GetDpiForWindow(view));
    // RTF cell boundaries reserve five decimal digits.
    return std::clamp(width - 180, 300, 99999);
}

bool display(RtfDocument& doc) {
    tableWidth = pageWidth();
    doc.fitTables(tableWidth);
    std::string_view input(doc.bytes);
    EDITSTREAM stream{reinterpret_cast<DWORD_PTR>(&input), 0, readChunk};
    SendMessageW(view, EM_STREAMIN, SF_RTF, reinterpret_cast<LPARAM>(&stream));
    return !stream.dwError;
}

LONG readingPosition() {
    const auto line = SendMessageW(view, EM_GETFIRSTVISIBLELINE, 0, 0);
    return static_cast<LONG>(SendMessageW(view, EM_LINEINDEX, line, 0));
}

void scrollTo(LONG position) {
    const auto line = SendMessageW(view, EM_EXLINEFROMCHAR, 0, position);
    if (line >= 0)
        SendMessageW(view, EM_LINESCROLL, 0, line - SendMessageW(view, EM_GETFIRSTVISIBLELINE, 0, 0));
}

void restoreView(CHARRANGE selection, LONG anchor) {
    SendMessageW(view, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&selection));
    scrollTo(anchor);
    SendMessageW(view, WM_SETREDRAW, TRUE, 0);
    RedrawWindow(view, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME);
}

void reflow(bool changeWidth = false) {
    if (!changeWidth && (document.tables.empty() || tableWidth == pageWidth())) return;
    CHARRANGE selection{};
    SendMessageW(view, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selection));
    const auto anchor = readingPosition();
    SendMessageW(view, WM_SETREDRAW, FALSE, 0);
    if (changeWidth) layoutPage();
    if (!document.tables.empty() && tableWidth != pageWidth()) display(document);
    restoreView(selection, anchor);
}

bool renderDocument(std::string_view bytes, bool night) {
    auto rtf = renderRtf(bytes, night);
    if (rtf.bytes.empty() || !display(rtf)) return false;
    if (rtf.tables.empty()) std::string{}.swap(rtf.bytes);
    document = std::move(rtf);
    return true;
}

void toggleTheme() {
    CHARRANGE selection{};
    SendMessageW(view, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selection));
    const auto anchor = readingPosition();
    SendMessageW(view, WM_SETREDRAW, FALSE, 0);
    // Render the same source, not a possibly changed or deleted file on disk.
    if (!current.empty() && !renderDocument(markdown, !dark)) {
        restoreView(selection, anchor);
        error(L"无法切换阅读主题。");
        return;
    }
    dark = !dark;
    paintBackground(window);
    restoreView(selection, anchor);
    CheckMenuItem(GetSubMenu(GetMenu(window), 2), ToggleDark, MF_BYCOMMAND | (dark ? MF_CHECKED : MF_UNCHECKED));
    readingBar::refresh(window, dark);
    savePreference(L"Dark", dark);
}

bool load(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return error(L"无法打开文件。");
    const std::streamoff size = file.tellg();
    if (size < 0 || size > 16 * 1024 * 1024) return error(L"无法读取，或文件超过 16 MiB。");
    std::string bytes(static_cast<size_t>(size), '\0');
    if (!file.seekg(0).read(bytes.data(), size)) return error(L"读取失败。");
    if (bytes.compare(0, 3, "\xef\xbb\xbf") == 0) bytes.erase(0, 3);
    int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(),
                                    static_cast<int>(bytes.size()), nullptr, 0);
    if (!count && !bytes.empty()) return error(L"请使用 UTF-8 编码。");
    if (!renderDocument(bytes, dark)) return error(L"Markdown 渲染失败。");
    markdown = std::move(bytes);
    SendMessageW(view, EM_SETSEL, 0, 0);
    SendMessageW(view, WM_VSCROLL, SB_TOP, 0);
    current = path;
    EnableMenuItem(GetMenu(window), Reload, MF_BYCOMMAND | MF_ENABLED);
    SetWindowTextW(window, (path.filename().wstring() + L"  ·  wimd").c_str());
    return true;
}

void updateNavigation() {
    EnableMenuItem(GetMenu(window), Back, MF_BYCOMMAND | (backStack.empty() ? MF_GRAYED : MF_ENABLED));
    EnableMenuItem(GetMenu(window), Forward, MF_BYCOMMAND | (forwardStack.empty() ? MF_GRAYED : MF_ENABLED));
}

bool navigate(const LinkTarget& target) {
    if (!target.web.empty()) {
        if (checking) return false;
        const auto prompt = L"在默认浏览器中打开以下地址？\n\n" + target.web;
        if (MessageBoxW(window, prompt.c_str(), L"外部链接", MB_YESNO | MB_DEFBUTTON2) != IDYES)
            return false;
        if (reinterpret_cast<INT_PTR>(ShellExecuteW(window, L"open", target.web.c_str(),
                                                   nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
            return error(L"无法打开网页。");
        return true;
    }
    Location from{current, readingPosition()};
    const bool different = target.file != current;
    if (different && !load(target.file)) return false;
    const LONG pos = headingPosition(view, document.headings, target.fragment);
    if (pos < 0 && !different) return error(L"未找到对应标题。");
    if (!from.path.empty()) backStack.push_back(std::move(from));
    forwardStack.clear();
    updateNavigation();
    if (pos < 0) return error(L"已打开文档，但未找到对应标题。");
    SendMessageW(view, EM_SETSEL, pos, pos);
    scrollTo(pos);
    return true;
}

void travel(std::vector<Location>& from, std::vector<Location>& to) {
    if (from.empty()) return;
    Location here{current, readingPosition()};
    const auto& dest = from.back();
    if (dest.path != current && !load(dest.path)) return;
    SendMessageW(view, EM_SETSEL, dest.position, dest.position);
    scrollTo(dest.position);
    to.push_back(std::move(here));
    from.pop_back();
    updateNavigation();
}

void showFind() {
    if (findDialog) {
        SetForegroundWindow(findDialog);
        return;
    }
    findOptions.lStructSize = sizeof(findOptions);
    findOptions.hwndOwner = window;
    findOptions.lpstrFindWhat = query;
    findOptions.wFindWhatLen = static_cast<WORD>(std::size(query));
    findOptions.Flags = FR_DOWN | FR_HIDEWHOLEWORD | (findOptions.Flags & FR_MATCHCASE);
    findDialog = FindTextW(&findOptions);
}

bool findNext(bool down) {
    if (!query[0]) { showFind(); return false; }
    if (findText(view, query, down, (findOptions.Flags & FR_MATCHCASE) != 0)) return true;
    if (!checking) MessageBoxW(findDialog ? findDialog : window, L"没有找到匹配的文字。", L"查找", MB_OK);
    return false;
}

bool choose() {
    std::vector<wchar_t> path(32768);
    OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner = window;
    dialog.lpstrFile = path.data();
    dialog.nMaxFile = static_cast<DWORD>(path.size());
    dialog.lpstrFilter = L"Markdown\0*.md;*.markdown;*.mdown\0All files\0*.*\0";
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    return GetOpenFileNameW(&dialog) && navigate({path.data()});
}

void paintClient(HWND hwnd, HDC dc) {
    // WS_CLIPCHILDREN leaves only the bar and exposed margins to the parent.
    RECT client{};
    GetClientRect(hwnd, &client);
    SetDCBrushColor(dc, palette(dark).background);
    FillRect(dc, &client, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    readingBar::paint(hwnd, dc, dark);
}

LRESULT CALLBACK handle(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == findMessage && findMessage) {
        if (findOptions.Flags & FR_DIALOGTERM) findDialog = nullptr;
        else if (findOptions.Flags & FR_FINDNEXT) findNext((findOptions.Flags & FR_DOWN) != 0);
        return 0;
    }
    switch (msg) {
    case WM_CREATE:
        if (!readingBar::create(hwnd)) return -1;
        readingBar::refresh(hwnd, dark);
        view = CreateWindowExW(0, MSFTEDIT_CLASS, nullptr,
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_DISABLENOSCROLL | ES_MULTILINE | ES_READONLY | ES_NOHIDESEL,
            0, 0, 0, 0, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!view || !SendMessageW(view, EM_SETOLECALLBACK, 0, reinterpret_cast<LPARAM>(&pictures))) return -1;
        SendMessageW(view, EM_SETEVENTMASK, 0, ENM_LINK);
        SendMessageW(view, EM_EXLIMITTEXT, 0, 64 * 1024 * 1024);
        paintBackground(hwnd);
        return 0;
    case WM_PRINTCLIENT:
        paintClient(hwnd, reinterpret_cast<HDC>(w));
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(hwnd, &ps);
        paintClient(hwnd, dc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DRAWITEM: {
        const auto* item = reinterpret_cast<DRAWITEMSTRUCT*>(l);
        if (item->CtlType != ODT_BUTTON) break;
        readingBar::drawButton(*item, widthMode, dark);
        return TRUE;
    }
    case WM_GETMINMAXINFO: {
        auto* limits = reinterpret_cast<MINMAXINFO*>(l);
        limits->ptMinTrackSize.x = MulDiv(340, GetDpiForWindow(hwnd), 96);
        limits->ptMinTrackSize.y = MulDiv(220, GetDpiForWindow(hwnd), 96);
        return 0;
    }
    case WM_NOTIFY: {
        const auto* hdr = reinterpret_cast<NMHDR*>(l);
        if (hdr->hwndFrom == view && hdr->code == EN_LINK) {
            const auto* link = reinterpret_cast<ENLINK*>(l);
            if (link->msg == WM_LBUTTONUP) {
                const int index = linkIndex(view, link->chrg.cpMin, link->chrg.cpMax);
                if (index >= 0) PostMessageW(hwnd, FollowLink, index, 0);
            }
        }
        break;
    }
    case FollowLink:
        if (w < document.links.size()) {
            const auto target = resolveLink(current, document.links[w]);
            if (target) navigate(*target);
            else error(L"仅支持标题、相对 Markdown 路径和 HTTP(S) 网页。");
        }
        return 0;
    case WM_COMMAND:
        if (l && LOWORD(w) >= Narrow && LOWORD(w) <= ToggleDark) {
            if (HIWORD(w) != BN_CLICKED) return 0;
            SetFocus(view);
        }
        switch (LOWORD(w)) {
        case CopyText: SendMessageW(view, WM_COPY, 0, 0); return 0;
        case SelectAllText: SendMessageW(view, EM_SETSEL, 0, -1); return 0;
        case Open: choose(); return 0;
        case Reload: {
            const LONG pos = readingPosition();
            if (!current.empty() && load(current)) scrollTo(pos);
            return 0;
        }
        case Back: travel(backStack, forwardStack); return 0;
        case Forward: travel(forwardStack, backStack); return 0;
        case Find: showFind(); return 0;
        case Next: findNext(true); return 0;
        case Previous: findNext(false); return 0;
        case Narrow:
        case Standard:
        case Wide:
        case FullWidth:
            if (widthMode == LOWORD(w)) return 0;
            widthMode = LOWORD(w);
            readingBar::refresh(hwnd, dark);
            CheckMenuRadioItem(GetSubMenu(GetMenu(hwnd), 2), Narrow, FullWidth, widthMode, MF_BYCOMMAND);
            reflow(true);
            savePreference(L"Width", widthMode - Narrow);
            return 0;
        case ToggleDark: toggleTheme(); return 0;
        case Exit: DestroyWindow(hwnd); return 0;
        }
        break;
    case WM_TIMER:
        if (w == ReflowTimer) {
            KillTimer(hwnd, ReflowTimer);
            reflow();
            return 0;
        }
        break;
    case WM_SIZE: {
        if (w == SIZE_MINIMIZED) return 0;
        layoutPage();
        if (!document.tables.empty()) SetTimer(hwnd, ReflowTimer, 150, nullptr);
        return 0;
    }
    case WM_SETFOCUS: SetFocus(view); return 0;
    case WM_DESTROY: readingBar::destroy(); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, w, l);
}
}

bool findText(HWND view, wchar_t* query, bool down, bool matchCase) {
    CHARRANGE sel{};
    SendMessageW(view, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&sel));
    GETTEXTLENGTHEX length{GTL_NUMCHARS | GTL_PRECISE, 1200};
    const LONG end = static_cast<LONG>(SendMessageW(view, EM_GETTEXTLENGTHEX,
                                                   reinterpret_cast<WPARAM>(&length), 0));
    FINDTEXTEXW match{{down ? sel.cpMax : sel.cpMin, down ? -1L : 0L}, query};
    const DWORD flags = (down ? FR_DOWN : 0) | (matchCase ? FR_MATCHCASE : 0);
    for (int pass = 0; pass < 2; ++pass) {
        if (SendMessageW(view, EM_FINDTEXTEXW, flags, reinterpret_cast<LPARAM>(&match)) >= 0) {
            SendMessageW(view, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&match.chrgText));
            SendMessageW(view, EM_SCROLLCARET, 0, 0);
            return true;
        }
        match.chrg.cpMin = down ? 0 : end;
    }
    return false;
}

int runReader(HINSTANCE instance, int show, ReaderCheck check) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
    int argc = 0;
    auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return 1;
    checking = check != nullptr;
    readPreferences();
    std::wstring path = argc > 1 ? argv[1] : L"";
    LocalFree(argv);

    if (FAILED(OleInitialize(nullptr))) return 1;
    struct Cleanup { ~Cleanup() { OleUninitialize(); } } cleanup;
    if (!LoadLibraryExW(L"Msftedit.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) return 1;
    findMessage = RegisterWindowMessageW(FINDMSGSTRINGW);
    WNDCLASSEXW cls{sizeof(WNDCLASSEXW)};
    cls.hInstance = instance;
    cls.lpfnWndProc = handle;
    cls.lpszClassName = L"WimdReader";
    cls.hCursor = LoadCursor(nullptr, IDC_ARROW);
    auto icon = [instance](int width, int height) {
        return static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(IDI_WIMD),
            IMAGE_ICON, GetSystemMetrics(width), GetSystemMetrics(height), LR_SHARED));
    };
    cls.hIcon = icon(SM_CXICON, SM_CYICON);
    cls.hIconSm = icon(SM_CXSMICON, SM_CYSMICON);
    if (!RegisterClassExW(&cls)) return 1;
    const int dpi = GetDpiForSystem();
    window = CreateWindowW(cls.lpszClassName, L"wimd", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, MulDiv(960, dpi, 96), MulDiv(740, dpi, 96),
        nullptr, fileMenu(), instance, nullptr);
    if (!window) return 1;
    layoutPage();
    if (path.empty()) SetWindowTextW(view, L"  文件 → 打开…    Ctrl+O");
    else if (!load(path)) return 1;
    if (check) return check(window, view, document);
    ShowWindow(window, show);
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (findDialog && IsDialogMessageW(findDialog, &msg)) continue;
        if (msg.message == WM_SYSKEYDOWN && (GetKeyState(VK_MENU) < 0) &&
            (msg.wParam == VK_LEFT || msg.wParam == VK_RIGHT)) {
            SendMessageW(window, WM_COMMAND, msg.wParam == VK_LEFT ? Back : Forward, 0);
            continue;
        }
        if (msg.message == WM_KEYDOWN) {
            bool ctrl = GetKeyState(VK_CONTROL) < 0;
            if (ctrl && msg.wParam >= '1' && msg.wParam <= '4') {
                SendMessageW(window, WM_COMMAND, Narrow + msg.wParam - '1', 0);
                continue;
            }
            if (ctrl && msg.wParam == 'D') {
                if (!(msg.lParam & (1u << 30))) SendMessageW(window, WM_COMMAND, ToggleDark, 0);
                continue;
            }
            if (ctrl && msg.wParam == 'A') { SendMessageW(window, WM_COMMAND, SelectAllText, 0); continue; }
            if (ctrl && msg.wParam == 'F') { showFind(); continue; }
            if (msg.wParam == VK_F3) { findNext(GetKeyState(VK_SHIFT) >= 0); continue; }
            if (ctrl && msg.wParam == 'O') { SendMessageW(window, WM_COMMAND, Open, 0); continue; }
            if (ctrl && msg.wParam == 'W') { SendMessageW(window, WM_COMMAND, Exit, 0); continue; }
            if (msg.wParam == VK_F5) { SendMessageW(window, WM_COMMAND, Reload, 0); continue; }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
