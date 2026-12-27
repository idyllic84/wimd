#pragma once
#include <string>
#include <string_view>

// One budget per document. Return an empty string to preserve the source.
class Diagrams {
public:
    std::string png(std::string_view source, bool dark);
private:
    int remaining = 24;
    unsigned long long deadline = 0;
};
