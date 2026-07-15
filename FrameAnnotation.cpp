#include "FrameAnnotation.h"

#include <objidl.h>
#include <gdiplus.h>

namespace
{
constexpr float kFrameWidth = 4.0F;

Gdiplus::Color ToGdiplusColor(COLORREF color)
{
    return Gdiplus::Color(255, GetRValue(color), GetGValue(color), GetBValue(color));
}
}

void MoveFrame(FrameAnnotation& frame, LONG dx, LONG dy)
{
    OffsetRect(&frame.bounds, dx, dy);
}

void DrawFrame(Gdiplus::Graphics& graphics, const FrameAnnotation& frame, int offsetX, int offsetY)
{
    const LONG width = frame.bounds.right - frame.bounds.left;
    const LONG height = frame.bounds.bottom - frame.bounds.top;
    if (width < 2 || height < 2)
    {
        return;
    }

    Gdiplus::Pen pen(ToGdiplusColor(frame.color), kFrameWidth);
    pen.SetAlignment(Gdiplus::PenAlignmentInset);
    graphics.DrawRectangle(
        &pen,
        static_cast<Gdiplus::REAL>(frame.bounds.left - offsetX),
        static_cast<Gdiplus::REAL>(frame.bounds.top - offsetY),
        static_cast<Gdiplus::REAL>(width),
        static_cast<Gdiplus::REAL>(height));
}
