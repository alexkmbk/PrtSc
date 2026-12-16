#include "BrushAnnotation.h"

#include <objidl.h>
#include <gdiplus.h>

void MoveBrushAnnotation(BrushAnnotation& brush, LONG dx, LONG dy)
{
    for (POINT& point : brush.points)
    {
        point.x += dx;
        point.y += dy;
    }
}

void DrawBrushAnnotation(Gdiplus::Graphics& graphics, const BrushAnnotation& brush, int offsetX, int offsetY)
{
    if (brush.points.empty() || brush.width <= 0)
    {
        return;
    }

    const Gdiplus::Color color(brush.alpha, GetRValue(brush.color), GetGValue(brush.color), GetBValue(brush.color));
    const auto width = static_cast<Gdiplus::REAL>(brush.width);

    if (brush.points.size() == 1)
    {
        Gdiplus::SolidBrush fill(color);
        graphics.FillEllipse(
            &fill,
            static_cast<Gdiplus::REAL>(brush.points.front().x - offsetX) - (width / 2.0F),
            static_cast<Gdiplus::REAL>(brush.points.front().y - offsetY) - (width / 2.0F),
            width,
            width);
        return;
    }

    std::vector<Gdiplus::PointF> points;
    points.reserve(brush.points.size());
    for (const POINT& point : brush.points)
    {
        points.emplace_back(
            static_cast<Gdiplus::REAL>(point.x - offsetX),
            static_cast<Gdiplus::REAL>(point.y - offsetY));
    }

    // A single path keeps semi-transparent strokes uniform where segments overlap.
    Gdiplus::GraphicsPath path;
    path.AddLines(points.data(), static_cast<INT>(points.size()));

    Gdiplus::Pen pen(color, width);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    graphics.DrawPath(&pen, &path);
}
