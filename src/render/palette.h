#pragma once
#include <windows.h>

struct Palette {
    COLORREF background;
    // RTF indices 1..7: text, link, quote, header/inline, grid, code, diagram.
    COLORREF colors[7];
};

inline constexpr Palette lightPalette{
    RGB(255, 255, 255),
    {RGB(32, 42, 55), RGB(18, 92, 168), RGB(88, 105, 122), RGB(238, 243, 248),
     RGB(156, 173, 191), RGB(242, 244, 247), RGB(237, 245, 255)}
};

inline constexpr Palette darkPalette{
    RGB(24, 28, 35),
    {RGB(225, 231, 240), RGB(119, 190, 255), RGB(170, 185, 204), RGB(48, 60, 76),
     RGB(86, 104, 127), RGB(35, 42, 53), RGB(32, 46, 64)}
};

inline const Palette& palette(bool dark) {
    return dark ? darkPalette : lightPalette;
}
