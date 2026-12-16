#pragma once

#include <vector>
#include <windows.h>

namespace Gdiplus
{
class Graphics;
}

inline constexpr int kHighlighterWidthDips = 18;
inline constexpr int kBrushWidthDips = 18;
inline constexpr BYTE kHighlighterAlpha = 110;
inline constexpr COLORREF kHighlighterColor = RGB(255, 230, 0);

struct BrushAnnotation
{
    std::vector<POINT> points;
    COLORREF color = RGB(255, 0, 0);
    BYTE alpha = 255;
    int width = kBrushWidthDips;
};

void MoveBrushAnnotation(BrushAnnotation& brush, LONG dx, LONG dy);
void DrawBrushAnnotation(Gdiplus::Graphics& graphics, const BrushAnnotation& brush, int offsetX = 0, int offsetY = 0);
