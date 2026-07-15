#pragma once

#include <windows.h>

namespace Gdiplus
{
class Graphics;
}

struct FrameAnnotation
{
    RECT bounds{};
    COLORREF color = RGB(255, 0, 0);
};

void MoveFrame(FrameAnnotation& frame, LONG dx, LONG dy);
void DrawFrame(Gdiplus::Graphics& graphics, const FrameAnnotation& frame, int offsetX = 0, int offsetY = 0);
