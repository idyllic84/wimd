#include "navigation.h"
#include <richedit.h>
#include <richole.h>
#include <tom.h>
#include <wrl/client.h>
#include <algorithm>
#include <charconv>
#include <cwctype>

namespace {
std::wstring decode(std::string_view s, bool percent) {
    std::string bytes;
    for (size_t i = 0; i < s.size(); ++i) {
        if (percent && s[i] == '%' && i + 2 < s.size()) {
            unsigned value = 0;
            auto first = s.data() + i + 1;
            if (std::from_chars(first, first + 2, value, 16).ptr == first + 2) {
                bytes += static_cast<char>(value);
                i += 2;
                continue;
            }
        }
        bytes += s[i];
    }
    if (bytes.empty()) return {};
    std::wstring text(bytes.size(), L'\0');
    int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(),
        static_cast<int>(bytes.size()), text.data(), static_cast<int>(text.size()));
    text.resize(size);
    if (std::any_of(text.begin(), text.end(), [](wchar_t c) { return c < 32; })) return {};
    return text;
}

std::wstring slug(std::wstring_view title) {
    std::wstring result;
    for (auto ch : title) {
        if (iswspace(ch) || ch == L'·' || ch == L'—') {
            if (!result.empty() && result.back() != '-') result += '-';
        } else if (iswalnum(ch) || ch == '-' || ch == '_' || (ch >= 128 && !iswpunct(ch))) {
            result += static_cast<wchar_t>(towlower(ch));
        }
    }
    if (!result.empty() && result.back() == '-') result.pop_back();
    return result;
}
}

std::optional<LinkTarget> resolveLink(const std::filesystem::path& current, std::string href) {
    if (href.empty() || href.size() > 8192) return {};
    for (size_t i = 0; (i = href.find("&amp;", i)) != std::string::npos; ++i)
        href.replace(i, 5, "&");
    const auto url = decode(href, false);
    if (!_wcsnicmp(url.c_str(), L"https://", 8) || !_wcsnicmp(url.c_str(), L"http://", 7))
        return LinkTarget{{}, {}, url};

    const auto hash = href.find('#');
    LinkTarget target{current};
    if (hash != std::string::npos) {
        target.fragment = decode(std::string_view(href).substr(hash + 1), true);
        if (hash + 1 < href.size() && target.fragment.empty()) return {};
        href.resize(hash);
    }
    if (!href.empty()) {
        const std::filesystem::path relative = decode(href, true);
        if (relative.has_root_path() || relative.native().find(L':') != std::wstring::npos) return {};
        const auto ext = relative.extension().wstring();
        if (_wcsicmp(ext.c_str(), L".md") && _wcsicmp(ext.c_str(), L".markdown") &&
            _wcsicmp(ext.c_str(), L".mdown")) return {};
        target.file = (current.parent_path() / relative).lexically_normal();
    }
    return target;
}

// Resolve the actual field under the pointer, even when several links share a label.
int linkIndex(HWND view, LONG start, LONG end) {
    using Microsoft::WRL::ComPtr;
    ComPtr<IRichEditOle> ole;
    ComPtr<ITextDocument> doc;
    ComPtr<ITextRange> range;
    ComPtr<ITextRange2> rich;
    if (!SendMessageW(view, EM_GETOLEINTERFACE, 0, reinterpret_cast<LPARAM>(ole.GetAddressOf())) ||
        FAILED(ole.As(&doc)) || FAILED(doc->Range(start, end, &range)) ||
        FAILED(range.As(&rich))) return -1;
    BSTR url = nullptr;
    if (FAILED(rich->GetURL(&url)) || !url) return -1;
    std::wstring target(url, SysStringLen(url));
    SysFreeString(url);
    if (target.size() >= 2 && target.front() == '"' && target.back() == '"')
        target = target.substr(1, target.size() - 2);
    if (target.compare(0, 6, L"mdref:")) return -1;
    return _wtoi(target.c_str() + 6);
}

LONG headingPosition(HWND view, const std::vector<std::wstring>& headings, const std::wstring& fragment) {
    if (fragment.empty()) return 0;
    const auto key = slug(fragment);
    for (const auto& title : headings) {
        if (key.empty() || title.empty() || slug(title) != key) continue;
        FINDTEXTEXW match{{0, -1}, const_cast<wchar_t*>(title.c_str())};
        CHARRANGE saved{};
        SendMessageW(view, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&saved));
        LONG position = -1;
        while (SendMessageW(view, EM_FINDTEXTEXW, FR_DOWN | FR_MATCHCASE,
                            reinterpret_cast<LPARAM>(&match)) >= 0) {
            SendMessageW(view, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&match.chrgText));
            PARAFORMAT2 format{};
            format.cbSize = sizeof(format);
            SendMessageW(view, EM_GETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&format));
            if (format.bOutlineLevel < 6) {
                position = match.chrgText.cpMin;
                break;
            }
            match.chrg.cpMin = match.chrgText.cpMax;
        }
        SendMessageW(view, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&saved));
        return position;
    }
    return -1;
}
