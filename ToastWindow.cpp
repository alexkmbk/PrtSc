#include "ToastWindow.h"

#include <algorithm>

namespace
{
constexpr wchar_t kToastWindowClassName[] = L"PrtScToastWindow";
constexpr wchar_t kToastTitle[] = L"Text copied";
constexpr UINT_PTR kFadeTimerId = 1;
constexpr UINT kTimerIntervalMilliseconds = 30;
constexpr ULONGLONG kDisplayDurationMilliseconds = 3000;
constexpr ULONGLONG kFadeDurationMilliseconds = 600;
constexpr BYTE kMaximumOpacity = 235;
constexpr size_t kMaximumTextLength = 500;
constexpr int kBaseDpi = 96;
constexpr int kToastWidthDips = 420;
constexpr int kMaximumTextHeightDips = 96;
constexpr int kPaddingDips = 16;
constexpr int kTitleHeightDips = 20;
constexpr int kTitleGapDips = 7;
constexpr int kScreenMarginDips = 16;
constexpr int kCornerRadiusDips = 14;

UINT GetWindowDpi(HWND hwnd)
{
    using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
    static const auto getDpiForWindow = []()
    {
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        return user32 != nullptr
            ? reinterpret_cast<GetDpiForWindowFn>(GetProcAddress(user32, "GetDpiForWindow"))
            : nullptr;
    }();

    if (getDpiForWindow != nullptr)
    {
        const UINT dpi = getDpiForWindow(hwnd);
        if (dpi != 0)
        {
            return dpi;
        }
    }
    return kBaseDpi;
}

int ScaleForDpi(int value, UINT dpi)
{
    return MulDiv(value, static_cast<int>(dpi), kBaseDpi);
}
}

ToastWindow::~ToastWindow()
{
    Close();
}

bool ToastWindow::Show(HINSTANCE instance, const std::wstring& text, HMONITOR monitor)
{
    if (text.empty() || !EnsureWindow(instance))
    {
        return false;
    }

    text_ = text.substr(0, kMaximumTextLength);
    if (text.size() > kMaximumTextLength)
    {
        text_ += L"\x2026";
    }

    DestroyFonts();
    const UINT dpi = GetWindowDpi(hwnd_);
    titleFont_ = CreateFontW(
        -ScaleForDpi(13, dpi),
        0,
        0,
        0,
        FW_SEMIBOLD,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE,
        L"Segoe UI");
    textFont_ = CreateFontW(
        -ScaleForDpi(12, dpi),
        0,
        0,
        0,
        FW_NORMAL,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE,
        L"Segoe UI");

    const int padding = ScaleForDpi(kPaddingDips, dpi);
    const int toastWidth = ScaleForDpi(kToastWidthDips, dpi);
    const int contentWidth = toastWidth - padding * 2;
    const int titleHeight = ScaleForDpi(kTitleHeightDips, dpi);
    const int titleGap = ScaleForDpi(kTitleGapDips, dpi);

    RECT measuredText{0, 0, contentWidth, 0};
    HDC windowDc = GetDC(hwnd_);
    HFONT previousFont = nullptr;
    if (windowDc != nullptr && textFont_ != nullptr)
    {
        previousFont = static_cast<HFONT>(SelectObject(windowDc, textFont_));
    }
    if (windowDc != nullptr)
    {
        DrawTextW(
            windowDc,
            text_.c_str(),
            static_cast<int>(text_.size()),
            &measuredText,
            DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
        if (previousFont != nullptr)
        {
            SelectObject(windowDc, previousFont);
        }
        ReleaseDC(hwnd_, windowDc);
    }

    const int maximumTextHeight = ScaleForDpi(kMaximumTextHeightDips, dpi);
    const int textHeight = std::clamp(
        static_cast<int>(measuredText.bottom - measuredText.top),
        ScaleForDpi(18, dpi),
        maximumTextHeight);
    const int toastHeight = padding * 2 + titleHeight + titleGap + textHeight;

    if (monitor == nullptr)
    {
        POINT origin{};
        monitor = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
    }

    MONITORINFO monitorInfo{};
    monitorInfo.cbSize = sizeof(monitorInfo);
    if (monitor == nullptr || GetMonitorInfoW(monitor, &monitorInfo) == FALSE)
    {
        return false;
    }

    const int margin = ScaleForDpi(kScreenMarginDips, dpi);
    const int x = monitorInfo.rcWork.right - toastWidth - margin;
    const int y = monitorInfo.rcWork.bottom - toastHeight - margin;

    HRGN windowRegion = CreateRoundRectRgn(
        0,
        0,
        toastWidth + 1,
        toastHeight + 1,
        ScaleForDpi(kCornerRadiusDips, dpi),
        ScaleForDpi(kCornerRadiusDips, dpi));
    if (windowRegion != nullptr && SetWindowRgn(hwnd_, windowRegion, FALSE) == 0)
    {
        DeleteObject(windowRegion);
    }

    SetLayeredWindowAttributes(hwnd_, 0, kMaximumOpacity, LWA_ALPHA);
    shownAt_ = GetTickCount64();
    SetTimer(hwnd_, kFadeTimerId, kTimerIntervalMilliseconds, nullptr);
    SetWindowPos(
        hwnd_,
        HWND_TOPMOST,
        x,
        y,
        toastWidth,
        toastHeight,
        SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(hwnd_, nullptr, TRUE);
    UpdateWindow(hwnd_);
    return true;
}

void ToastWindow::Close()
{
    if (hwnd_ != nullptr && IsWindow(hwnd_))
    {
        KillTimer(hwnd_, kFadeTimerId);
        DestroyWindow(hwnd_);
    }
    hwnd_ = nullptr;
    DestroyFonts();
}

bool ToastWindow::EnsureWindow(HINSTANCE instance)
{
    if (hwnd_ != nullptr && IsWindow(hwnd_))
    {
        return true;
    }

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = WindowProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = kToastWindowClassName;

    if (RegisterClassExW(&windowClass) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
    {
        return false;
    }

    hwnd_ = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        kToastWindowClassName,
        L"PrtSc OCR result",
        WS_POPUP,
        0,
        0,
        0,
        0,
        nullptr,
        nullptr,
        instance,
        this);
    return hwnd_ != nullptr;
}

void ToastWindow::Paint(HWND hwnd) const
{
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(hwnd, &paint);
    if (dc == nullptr)
    {
        return;
    }

    RECT clientRect{};
    GetClientRect(hwnd, &clientRect);
    HBRUSH background = CreateSolidBrush(RGB(32, 32, 32));
    FillRect(dc, &clientRect, background);
    DeleteObject(background);

    const UINT dpi = GetWindowDpi(hwnd);
    const int padding = ScaleForDpi(kPaddingDips, dpi);
    const int titleHeight = ScaleForDpi(kTitleHeightDips, dpi);
    const int titleGap = ScaleForDpi(kTitleGapDips, dpi);
    SetBkMode(dc, TRANSPARENT);

    RECT titleRect{
        padding,
        padding,
        clientRect.right - padding,
        padding + titleHeight,
    };
    HFONT previousFont = titleFont_ != nullptr
        ? static_cast<HFONT>(SelectObject(dc, titleFont_))
        : nullptr;
    SetTextColor(dc, RGB(255, 255, 255));
    DrawTextW(dc, kToastTitle, -1, &titleRect, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

    if (textFont_ != nullptr)
    {
        SelectObject(dc, textFont_);
    }
    SetTextColor(dc, RGB(225, 225, 225));
    RECT textRect{
        padding,
        titleRect.bottom + titleGap,
        clientRect.right - padding,
        clientRect.bottom - padding,
    };
    DrawTextW(
        dc,
        text_.c_str(),
        static_cast<int>(text_.size()),
        &textRect,
        DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_NOPREFIX);

    if (previousFont != nullptr)
    {
        SelectObject(dc, previousFont);
    }
    EndPaint(hwnd, &paint);
}

void ToastWindow::UpdateOpacity(HWND hwnd)
{
    const ULONGLONG elapsed = GetTickCount64() - shownAt_;
    if (elapsed >= kDisplayDurationMilliseconds)
    {
        KillTimer(hwnd, kFadeTimerId);
        ShowWindow(hwnd, SW_HIDE);
        return;
    }

    const ULONGLONG fadeStartsAt = kDisplayDurationMilliseconds - kFadeDurationMilliseconds;
    if (elapsed >= fadeStartsAt)
    {
        const ULONGLONG remaining = kDisplayDurationMilliseconds - elapsed;
        const BYTE opacity = static_cast<BYTE>(kMaximumOpacity * remaining / kFadeDurationMilliseconds);
        SetLayeredWindowAttributes(hwnd, 0, opacity, LWA_ALPHA);
    }
}

void ToastWindow::DestroyFonts()
{
    if (titleFont_ != nullptr)
    {
        DeleteObject(titleFont_);
        titleFont_ = nullptr;
    }
    if (textFont_ != nullptr)
    {
        DeleteObject(textFont_);
        textFont_ = nullptr;
    }
}

LRESULT CALLBACK ToastWindow::WindowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    ToastWindow* toast = reinterpret_cast<ToastWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE)
    {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lparam);
        toast = static_cast<ToastWindow*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(toast));
    }

    switch (message)
    {
    case WM_PAINT:
        if (toast != nullptr)
        {
            toast->Paint(hwnd);
        }
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_TIMER:
        if (toast != nullptr && wparam == kFadeTimerId)
        {
            toast->UpdateOpacity(hwnd);
        }
        return 0;

    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;

    case WM_NCHITTEST:
        return HTTRANSPARENT;

    case WM_NCDESTROY:
        if (toast != nullptr)
        {
            toast->hwnd_ = nullptr;
        }
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        return 0;

    default:
        return DefWindowProcW(hwnd, message, wparam, lparam);
    }
}
