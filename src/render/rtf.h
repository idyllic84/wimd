#pragma once
#include <string>
#include <string_view>
#include <vector>

struct RtfDocument {
    struct Table {
        std::vector<unsigned> weights;
        std::vector<size_t> boundaries;
    };
    struct Diagram {
        size_t widthOffset, heightOffset;
        int width, height;
    };
    std::vector<Diagram> diagrams;
    std::string bytes;
    std::vector<Table> tables;
    std::vector<std::string> links;
    std::vector<std::wstring> headings;
    void fitTables(int widthTwips);
};

RtfDocument renderRtf(std::string_view markdown, bool dark);
