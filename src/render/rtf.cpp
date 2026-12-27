#include "rtf.h"
#include "palette.h"
#include "math_symbols.h"
#include "diagram.h"
#include <windows.h>
#include <md4c.h>
#include <shlwapi.h>
#include <wincodec.h>
#include <wrl/client.h>
extern "C" {
#include <entity.h>
}
#include <algorithm>
#include <numeric>

namespace {
constexpr int panelPadding = 210;

// RichEdit on Windows does not import PNG blips reliably. Wrap a decoded
// bitmap in an in-memory WMF, which the native RTF reader understands.
std::vector<unsigned char> metafile(const std::string& png, UINT& width, UINT& height) {
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(png.data()), static_cast<UINT>(png.size())));
    if (!stream || FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                           IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&width, &height)) ||
        !width || !height || width > 1441 || height > 2049 ||
        FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat24bppBGR, WICBitmapDitherTypeNone,
                                     nullptr, 0, WICBitmapPaletteTypeCustom))) return {};

    const UINT stride = (width * 3 + 3) & ~3u;
    std::vector<BYTE> pixels(stride * height);
    if (FAILED(converter->CopyPixels(nullptr, stride, stride * height, pixels.data()))) return {};
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -static_cast<LONG>(height);
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    HDC dc = CreateMetaFileW(nullptr);
    if (!dc) return {};
    SetMapMode(dc, MM_ANISOTROPIC);
    SetWindowExtEx(dc, width, height, nullptr);
    StretchDIBits(dc, 0, 0, width, height, 0, 0, width, height, pixels.data(), &info, DIB_RGB_COLORS, SRCCOPY);
    HMETAFILE handle = CloseMetaFile(dc);
    if (!handle) return {};
    const UINT size = GetMetaFileBitsEx(handle, 0, nullptr);
    std::vector<BYTE> bytes(size);
    if (GetMetaFileBitsEx(handle, size, bytes.data()) != size) bytes.clear();
    DeleteMetaFile(handle);
    return bytes;
}

struct List {
    bool ordered;
    unsigned next;
};

struct Writer {
    RtfDocument document;
    std::string& out = document.bytes;
    bool dark;
    explicit Writer(bool dark) : dark(dark) {
        out = R"({\rtf1\ansi\deff0\uc1{\fonttbl{\f0 Segoe UI;}{\f1 Consolas;}}{\colortbl;)";
        for (COLORREF color : palette(dark).colors) {
            out += "\\red" + std::to_string(GetRValue(color))
                + "\\green" + std::to_string(GetGValue(color))
                + "\\blue" + std::to_string(GetBValue(color)) + ";";
        }
        out += '}';
    }
    std::vector<List> lists;
    int quotes = 0;
    bool pendingMarker = false;
    bool inParagraph = false;
    unsigned column = 0;
    unsigned cellUnits = 0;
    bool heading = false;
    bool inTitle = false;
    Diagrams diagrams;
    bool mermaid = false;
    size_t codeStart = 0;
    std::string source;

    void finishDiagram() {
        mermaid = false;
        const auto png = diagrams.png(source, dark);
        source.clear();
        if (png.empty()) return; // Keep the already escaped code block.
        UINT width = 0, height = 0;
        auto picture = metafile(png, width, height);
        if (picture.empty() || out.size() + picture.size() * 2 > 64 * 1024 * 1024) return;
        out.resize(codeStart);
        out += "\\qc ";
        out += "{\\pict\\wmetafile8\\picw" + std::to_string(width) + "\\pich" + std::to_string(height);
        out += "\\picwgoal";
        const auto widthOffset = out.size();
        out += "00000\\pichgoal";
        document.diagrams.push_back({widthOffset, out.size(),
            static_cast<int>(width * 15 / 2), static_cast<int>(height * 15 / 2)});
        out += "00000\n";
        const char* hex = "0123456789abcdef";
        for (unsigned char byte : picture) {
            out += hex[byte >> 4];
            out += hex[byte & 15];
        }
        out += '}';
    }

    // Emit signed UTF-16 code units, including both halves of surrogate pairs.
    void literal(wchar_t c) {
        if (inTitle) document.headings.back() += c;
        cellUnits += c < 0x2e80 ? 1 : 2;
        if (c == '\n') out += "\\line ";
        else if (c == '\t') out += "\\tab ";
        else if (c >= 32 && c < 127) {
            if (c == '\\' || c == '{' || c == '}') out += '\\';
            out += static_cast<char>(c);
        } else if (c != '\r') {
            out += "\\u" + std::to_string(static_cast<short>(c)) + "?";
        }
    }

    void codepoint(unsigned cp) {
        if (cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff) || !cp) cp = 0xfffd;
        if (cp >= 0x10000) {
            cp -= 0x10000;
            literal(static_cast<wchar_t>(0xd800 + (cp >> 10)));
            cp = 0xdc00 + (cp & 1023);
        }
        literal(static_cast<wchar_t>(cp));
    }

    bool entity(std::string_view s) {
        if (s.size() < 3) return false;
        if (s[1] == '#') {
            const bool hex = s[2] == 'x' || s[2] == 'X';
            codepoint(strtoul(std::string(s.substr(hex ? 3 : 2)).c_str(), nullptr, hex ? 16 : 10));
            return true;
        }
        const auto* value = entity_lookup(s.data(), s.size());
        if (!value) return false;
        for (auto cp : value->codepoints) if (cp) codepoint(cp);
        return true;
    }

    void paragraph(const std::string& style = "") {
        if (pendingMarker) {
            pendingMarker = false;
            out += style + " ";
            return;
        }
        if (inParagraph) out += "\\par\n";
        inParagraph = true;
        out += "\\pard\\plain\\f0\\fs24\\sa140\\li" + std::to_string(360 * (quotes + lists.size()));
        out += quotes ? "\\cf3" : "\\cf1";
        out += style + " ";
    }

    // RichEdit's character highlight stops at the last glyph. A shaded
    // cell paints the full reading width, including padding and blank lines.
    void beginPanel() {
        if (inParagraph) out += "\\par\n";
        inParagraph = pendingMarker = false;
        auto& panel = document.tables.emplace_back();
        panel.weights.push_back(1);
        out += "\\trowd\\trgaph" + std::to_string(panelPadding) + "\\trleft0";
        const char* color = mermaid ? "7" : "6";
        for (char edge : std::string_view("tlbr")) {
            out += "\\clbrdr";
            out += edge;
            out += "\\brdrs\\brdrw15\\brdrcf";
            out += color;
        }
        out += "\\clcbpat";
        out += color;
        out += "\\cellx";
        panel.boundaries.push_back(out.size());
        out += "00000\\pard\\intbl\\plain\\f1\\fs22\\cf1\\sb150\\sa150 ";
        codeStart = out.size();
    }

    void beginRow() {
        auto& table = document.tables.back();
        column = 0;
        out += "\\trowd\\trgaph100\\trleft0\\trrh420";
        for (size_t i = 0; i < table.weights.size(); ++i) {
            out += R"(\clvertalc\clbrdrt\brdrs\brdrw15\brdrcf5\clbrdrl\brdrs\brdrw15\brdrcf5)"
                   R"(\clbrdrb\brdrs\brdrw15\brdrcf5\clbrdrr\brdrs\brdrw15\brdrcf5)";
            if (heading) out += "\\clcbpat4";
            out += "\\cellx";
            table.boundaries.push_back(out.size());
            out += "00000";
        }
    }

    void enter(MD_BLOCKTYPE type, void* detail) {
        switch (type) {
        case MD_BLOCK_QUOTE: ++quotes; break;
        case MD_BLOCK_UL: lists.push_back({false, 0}); break;
        case MD_BLOCK_OL:
            lists.push_back({true, static_cast<MD_BLOCK_OL_DETAIL*>(detail)->start});
            break;
        case MD_BLOCK_LI: {
            auto& list = lists.back();
            auto& item = *static_cast<MD_BLOCK_LI_DETAIL*>(detail);
            paragraph("\\fi-320\\sa70");
            if (item.is_task) literal(item.task_mark == ' ' ? L'☐' : L'☑');
            else if (list.ordered) out += std::to_string(list.next) + ".";
            else literal(L'•');
            ++list.next;
            out += "\\tab ";
            pendingMarker = true;
            break;
        }
        case MD_BLOCK_H: {
            const int sizes[] = {46, 36, 30, 27, 25, 24};
            const unsigned level = static_cast<MD_BLOCK_H_DETAIL*>(detail)->level - 1;
            paragraph("\\b\\sb180\\outlinelevel" + std::to_string(level) + "\\fs" + std::to_string(sizes[level]));
            document.headings.emplace_back();
            inTitle = true;
            break;
        }
        case MD_BLOCK_HR: paragraph("\\brdrb\\brdrs\\brdrw12\\brdrcf3"); break;
        case MD_BLOCK_CODE: {
            const auto& lang = static_cast<MD_BLOCK_CODE_DETAIL*>(detail)->lang;
            mermaid = lang.size == 7 && !_strnicmp(lang.text, "mermaid", 7);
            beginPanel();
            break;
        }
        case MD_BLOCK_P: paragraph(); break;
        case MD_BLOCK_TABLE:
            if (inParagraph) out += "\\par\n";
            inParagraph = pendingMarker = false;
            document.tables.emplace_back().weights.resize(
                static_cast<MD_BLOCK_TABLE_DETAIL*>(detail)->col_count, 8);
            break;
        case MD_BLOCK_THEAD: heading = true; break;
        case MD_BLOCK_TR: beginRow(); break;
        case MD_BLOCK_TH:
        case MD_BLOCK_TD: {
            cellUnits = 0;
            out += "\\pard\\intbl\\plain\\f0\\fs23\\cf1\\sb50\\sa50";
            const auto align = static_cast<MD_BLOCK_TD_DETAIL*>(detail)->align;
            out += align == MD_ALIGN_RIGHT ? "\\qr" : align == MD_ALIGN_CENTER ? "\\qc" : "\\ql";
            if (heading) out += "\\b";
            out += ' ';
            break;
        }
        default: break;
        }
    }

    void leave(MD_BLOCKTYPE type) {
        if (type == MD_BLOCK_H) inTitle = false;
        switch (type) {
        case MD_BLOCK_QUOTE: --quotes; break;
        case MD_BLOCK_UL:
        case MD_BLOCK_OL: lists.pop_back(); break;
        case MD_BLOCK_LI: pendingMarker = false; break;
        case MD_BLOCK_TH:
        case MD_BLOCK_TD: {
            auto& weight = document.tables.back().weights[column++];
            weight = std::max(weight, std::min(40u, cellUnits + 2));
            out += "\\cell ";
            break;
        }
        case MD_BLOCK_TR: out += "\\row\n"; break;
        case MD_BLOCK_THEAD: heading = false; break;
        case MD_BLOCK_TABLE: out += "\\pard\\plain\n"; break;
        case MD_BLOCK_CODE:
            if (mermaid) finishDiagram();
            // MD4C terminates the last code line with a newline.
            if (out.size() >= codeStart + 6 && out.compare(out.size() - 6, 6, "\\line ") == 0)
                out.resize(out.size() - 6);
            out += "\\cell\\row\\pard\\plain\\fs10\\par\n";
            break;
        case MD_BLOCK_H:
        case MD_BLOCK_P:
        case MD_BLOCK_HR:
            out += "\\par\n";
            inParagraph = false;
            break;
        default: break;
        }
    }

    void span(MD_SPANTYPE type, void* detail) {
        out += '{';
        switch (type) {
        case MD_SPAN_STRONG: out += "\\b "; break;
        case MD_SPAN_EM: out += "\\i "; break;
        case MD_SPAN_DEL: out += "\\strike "; break;
        case MD_SPAN_CODE: out += "\\f1\\highlight4 "; break;
        case MD_SPAN_A: {
            // Only a generated index enters the field instruction, never untrusted URLs.
            const auto& href = static_cast<MD_SPAN_A_DETAIL*>(detail)->href;
            out += "\\field{\\*\\fldinst{HYPERLINK \"mdref:" + std::to_string(document.links.size())
                + "\"}}{\\fldrslt{\\cf2\\ul ";
            document.links.emplace_back(href.size ? href.text : "", href.size);
            break;
        }
        case MD_SPAN_IMG: out += "\\i\\cf3 [Image] "; break;
        default: break;
        }
    }
};
}

// Patch fixed-width RTF coordinates in place. This keeps every row aligned
// and allows resizing without parsing Markdown or rendering Mermaid again.
void RtfDocument::fitTables(int widthTwips) {
    auto patch = [&](size_t offset, int value) {
        for (int i = 4; i >= 0; --i) {
            bytes[offset + i] = static_cast<char>('0' + value % 10);
            value /= 10;
        }
    };
    for (const auto& diagram : diagrams) {
        const int available = std::max(1, widthTwips - 2 * panelPadding - 60);
        const int width = std::min(available, diagram.width);
        patch(diagram.widthOffset, width);
        patch(diagram.heightOffset, std::max(1, MulDiv(diagram.height, width, diagram.width)));
    }
    for (const auto& table : tables) {
        const auto& weights = table.weights;
        const unsigned total = std::accumulate(weights.begin(), weights.end(), 0u);
        unsigned sum = 0;
        size_t column = 0;
        for (auto offset : table.boundaries) {
            sum += weights[column++];
            patch(offset, MulDiv(widthTwips, sum, total));
            if (column == weights.size()) { column = 0; sum = 0; }
        }
    }
}

RtfDocument renderRtf(std::string_view markdown, bool dark) {
    Writer writer(dark);
    MD_PARSER parser{};
    parser.flags = MD_DIALECT_GITHUB | MD_FLAG_NOHTML;
    parser.enter_block = [](MD_BLOCKTYPE type, void* detail, void* data) {
        static_cast<Writer*>(data)->enter(type, detail);
        return 0;
    };
    parser.leave_block = [](MD_BLOCKTYPE type, void*, void* data) {
        static_cast<Writer*>(data)->leave(type);
        return 0;
    };
    parser.enter_span = [](MD_SPANTYPE type, void* detail, void* data) {
        static_cast<Writer*>(data)->span(type, detail);
        return 0;
    };
    parser.leave_span = [](MD_SPANTYPE type, void*, void* data) {
        static_cast<Writer*>(data)->out += type == MD_SPAN_A ? "}}}" : "}";
        return 0;
    };
    parser.text = [](MD_TEXTTYPE type, const char* text, MD_SIZE size, void* data) {
        auto& w = *static_cast<Writer*>(data);
        w.pendingMarker = false;
        std::string_view s(text, size);
        if (w.mermaid) w.source.append(s);
        if (type == MD_TEXT_SOFTBR) w.out += ' ';
        else if (type == MD_TEXT_BR) w.out += "\\line ";
        else if (type == MD_TEXT_NULLCHAR) w.literal(0xfffd);
        else if (size && (type != MD_TEXT_ENTITY || !w.entity(s))) {
            // A UTF-8 run never needs more UTF-16 units than its byte count.
            std::wstring units(size, L'\0');
            int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text,
                                        static_cast<int>(size), units.data(), static_cast<int>(size));
            if (!n) return 1;
            units.resize(n);
            if (type == MD_TEXT_NORMAL) replaceMathSymbols(units);
            for (wchar_t unit : units) w.literal(unit);
        }
        return 0;
    };
    if (md_parse(markdown.data(), static_cast<MD_SIZE>(markdown.size()), &parser, &writer))
        return {};
    writer.out += '}';
    return std::move(writer.document);
}
