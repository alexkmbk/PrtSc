#include "TextEditor.h"

#include "TextAnnotation.h"

#include <algorithm>
#include <cstdint>
#include <objidl.h>
#include <gdiplus.h>

namespace
{
bool IsHighSurrogate(wchar_t character)
{
    return character >= 0xD800 && character <= 0xDBFF;
}

bool IsLowSurrogate(wchar_t character)
{
    return character >= 0xDC00 && character <= 0xDFFF;
}

Gdiplus::Color ToGdiplusColor(COLORREF color)
{
    return Gdiplus::Color(255, GetRValue(color), GetGValue(color), GetBValue(color));
}
}

void TextEditor::Start(POINT position, RECT bounds, COLORREF color, int fontSizePixels)
{
    text_.clear();
    position_ = position;
    bounds_ = bounds;
    color_ = color;
    fontSizePixels_ = fontSizePixels;
    caretIndex_ = 0;
    isActive_ = true;
    isCaretVisible_ = true;
}

void TextEditor::Close()
{
    text_.clear();
    caretIndex_ = 0;
    isActive_ = false;
    isCaretVisible_ = false;
}

bool TextEditor::IsActive() const
{
    return isActive_;
}

bool TextEditor::HandleKeyDown(WPARAM key, bool isCtrlPressed, TextEditorCommand& command)
{
    command = TextEditorCommand::None;
    if (!isActive_)
    {
        return false;
    }

    if (key == VK_ESCAPE)
    {
        command = TextEditorCommand::Cancel;
        return true;
    }

    if (key == VK_RETURN)
    {
        if (isCtrlPressed)
        {
            command = TextEditorCommand::Commit;
        }
        else
        {
            text_.insert(caretIndex_, 1, L'\n');
            ++caretIndex_;
            ShowCaret();
        }
        return true;
    }

    switch (key)
    {
    case VK_BACK:
        if (caretIndex_ > 0)
        {
            const size_t previous = PreviousCharacter(caretIndex_);
            text_.erase(previous, caretIndex_ - previous);
            caretIndex_ = previous;
        }
        ShowCaret();
        return true;

    case VK_DELETE:
        if (caretIndex_ < text_.size())
        {
            text_.erase(caretIndex_, NextCharacter(caretIndex_) - caretIndex_);
        }
        ShowCaret();
        return true;

    case VK_LEFT:
        caretIndex_ = PreviousCharacter(caretIndex_);
        ShowCaret();
        return true;

    case VK_RIGHT:
        caretIndex_ = NextCharacter(caretIndex_);
        ShowCaret();
        return true;

    case VK_UP:
        MoveVertically(-1);
        ShowCaret();
        return true;

    case VK_DOWN:
        MoveVertically(1);
        ShowCaret();
        return true;

    default:
        return isCtrlPressed;
    }
}

bool TextEditor::HandleChar(wchar_t character)
{
    if (!isActive_ || character < L' ' || character == 0x7F)
    {
        return false;
    }

    text_.insert(caretIndex_, 1, character);
    ++caretIndex_;
    ShowCaret();
    return true;
}

void TextEditor::ToggleCaret()
{
    if (isActive_)
    {
        isCaretVisible_ = !isCaretVisible_;
    }
}

void TextEditor::ShowCaret()
{
    isCaretVisible_ = true;
}

void TextEditor::Draw(Gdiplus::Graphics& graphics) const
{
    if (!isActive_)
    {
        return;
    }

    DrawTextAnnotation(graphics, TextAnnotation{position_, text_, color_, fontSizePixels_});
    if (!isCaretVisible_)
    {
        return;
    }

    Gdiplus::FontFamily fontFamily(L"Segoe UI");
    Gdiplus::Font font(
        &fontFamily,
        static_cast<Gdiplus::REAL>(fontSizePixels_),
        Gdiplus::FontStyleRegular,
        Gdiplus::UnitPixel);
    Gdiplus::StringFormat format;
    format.SetFormatFlags(Gdiplus::StringFormatFlagsNoClip | Gdiplus::StringFormatFlagsMeasureTrailingSpaces);

    const size_t lineStart = LineStart(caretIndex_);
    const std::wstring linePrefix = text_.substr(lineStart, caretIndex_ - lineStart);
    Gdiplus::RectF measured{};
    if (!linePrefix.empty())
    {
        graphics.MeasureString(
            linePrefix.c_str(),
            static_cast<INT>(linePrefix.size()),
            &font,
            Gdiplus::PointF(0.0F, 0.0F),
            &format,
            &measured);
    }

    const size_t lineNumber = static_cast<size_t>(std::count(text_.begin(), text_.begin() + caretIndex_, L'\n'));
    const Gdiplus::REAL lineHeight = font.GetHeight(&graphics);
    const Gdiplus::REAL caretX = static_cast<Gdiplus::REAL>(position_.x) + measured.Width;
    const Gdiplus::REAL caretTop = static_cast<Gdiplus::REAL>(position_.y) + lineNumber * lineHeight;
    const Gdiplus::REAL caretBottom = std::min(
        caretTop + lineHeight,
        static_cast<Gdiplus::REAL>(bounds_.bottom));

    Gdiplus::Pen pen(ToGdiplusColor(color_), 1.0F);
    graphics.DrawLine(&pen, caretX, caretTop, caretX, caretBottom);
}

const std::wstring& TextEditor::Text() const
{
    return text_;
}

POINT TextEditor::Position() const
{
    return position_;
}

int TextEditor::FontSizePixels() const
{
    return fontSizePixels_;
}

size_t TextEditor::PreviousCharacter(size_t index) const
{
    if (index == 0)
    {
        return 0;
    }

    --index;
    if (index > 0 && IsLowSurrogate(text_[index]) && IsHighSurrogate(text_[index - 1]))
    {
        --index;
    }
    return index;
}

size_t TextEditor::NextCharacter(size_t index) const
{
    if (index >= text_.size())
    {
        return text_.size();
    }

    if (IsHighSurrogate(text_[index]) && index + 1 < text_.size() && IsLowSurrogate(text_[index + 1]))
    {
        return index + 2;
    }
    return index + 1;
}

size_t TextEditor::LineStart(size_t index) const
{
    if (index == 0)
    {
        return 0;
    }

    const size_t newline = text_.rfind(L'\n', index - 1);
    return newline == std::wstring::npos ? 0 : newline + 1;
}

size_t TextEditor::LineEnd(size_t index) const
{
    const size_t newline = text_.find(L'\n', index);
    return newline == std::wstring::npos ? text_.size() : newline;
}

size_t TextEditor::CharacterColumn(size_t lineStart, size_t index) const
{
    size_t column = 0;
    while (lineStart < index)
    {
        lineStart = NextCharacter(lineStart);
        ++column;
    }
    return column;
}

size_t TextEditor::IndexAtColumn(size_t lineStart, size_t lineEnd, size_t column) const
{
    size_t index = lineStart;
    while (index < lineEnd && column > 0)
    {
        index = NextCharacter(index);
        --column;
    }
    return std::min(index, lineEnd);
}

void TextEditor::MoveVertically(int direction)
{
    const size_t currentLineStart = LineStart(caretIndex_);
    const size_t column = CharacterColumn(currentLineStart, caretIndex_);

    if (direction < 0)
    {
        if (currentLineStart == 0)
        {
            return;
        }
        const size_t previousLineEnd = currentLineStart - 1;
        const size_t previousLineStart = LineStart(previousLineEnd);
        caretIndex_ = IndexAtColumn(previousLineStart, previousLineEnd, column);
        return;
    }

    const size_t currentLineEnd = LineEnd(caretIndex_);
    if (currentLineEnd >= text_.size())
    {
        return;
    }
    const size_t nextLineStart = currentLineEnd + 1;
    caretIndex_ = IndexAtColumn(nextLineStart, LineEnd(nextLineStart), column);
}
