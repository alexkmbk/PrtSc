#pragma once

#include <cstddef>
#include <string>
#include <windows.h>

namespace Gdiplus
{
class Graphics;
}

enum class TextEditorCommand
{
    None,
    Commit,
    Cancel,
};

class TextEditor
{
public:
    void Start(POINT position, RECT bounds, COLORREF color, int fontSizePixels);
    void Close();

    bool IsActive() const;
    bool HandleKeyDown(WPARAM key, bool isCtrlPressed, TextEditorCommand& command);
    bool HandleChar(wchar_t character);
    void ToggleCaret();
    void ShowCaret();
    void Draw(Gdiplus::Graphics& graphics) const;

    const std::wstring& Text() const;
    POINT Position() const;
    int FontSizePixels() const;

private:
    size_t PreviousCharacter(size_t index) const;
    size_t NextCharacter(size_t index) const;
    size_t LineStart(size_t index) const;
    size_t LineEnd(size_t index) const;
    size_t CharacterColumn(size_t lineStart, size_t index) const;
    size_t IndexAtColumn(size_t lineStart, size_t lineEnd, size_t column) const;
    void MoveVertically(int direction);

    std::wstring text_;
    POINT position_{};
    RECT bounds_{};
    COLORREF color_ = RGB(255, 0, 0);
    int fontSizePixels_ = 20;
    size_t caretIndex_ = 0;
    bool isActive_ = false;
    bool isCaretVisible_ = true;
};
