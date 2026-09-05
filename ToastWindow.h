#pragma once

#include <string>
#include <windows.h>

class ToastWindow
{
public:
    ToastWindow() = default;
    ~ToastWindow();

    ToastWindow(const ToastWindow&) = delete;
    ToastWindow& operator=(const ToastWindow&) = delete;

    bool Show(HINSTANCE instance, const std::wstring& text, HMONITOR monitor);
    void Close();

private:
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

    bool EnsureWindow(HINSTANCE instance);
    void Paint(HWND hwnd) const;
    void UpdateOpacity(HWND hwnd);
    void DestroyFonts();

    HWND hwnd_ = nullptr;
    HFONT titleFont_ = nullptr;
    HFONT textFont_ = nullptr;
    std::wstring text_;
    ULONGLONG shownAt_ = 0;
};
