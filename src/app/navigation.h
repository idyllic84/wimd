#pragma once
#include <windows.h>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

struct LinkTarget {
    std::filesystem::path file;
    std::wstring fragment;
    std::wstring web;
};

std::optional<LinkTarget> resolveLink(const std::filesystem::path& current, std::string href);
int linkIndex(HWND view, LONG start, LONG end);
LONG headingPosition(HWND view, const std::vector<std::wstring>& headings, const std::wstring& fragment);
