#pragma once

#include <windows.h>

constexpr UINT kCaptureToolbarCopyMessage = WM_APP + 100;
constexpr UINT kCaptureToolbarSaveMessage = WM_APP + 101;
constexpr UINT kCaptureToolbarCancelMessage = WM_APP + 102;
constexpr UINT kCaptureToolbarColorMessage = WM_APP + 103;
constexpr UINT kCaptureToolbarArrowMessage = WM_APP + 104;
constexpr UINT kCaptureToolbarOcrMessage = WM_APP + 105;
constexpr UINT kCaptureToolbarUndoAnnotationMessage = WM_APP + 106;
constexpr UINT kCaptureToolbarRedoAnnotationMessage = WM_APP + 107;
constexpr UINT kCaptureToolbarTextMessage = WM_APP + 108;
constexpr UINT kCaptureToolbarFrameMessage = WM_APP + 109;
constexpr UINT kCaptureToolbarHighlighterMessage = WM_APP + 110;
constexpr UINT kCaptureToolbarBrushMessage = WM_APP + 111;

void InitializeCaptureToolbarOcrSupport();

class CaptureToolbar
{
public:
    CaptureToolbar() = default;
    ~CaptureToolbar();

    CaptureToolbar(const CaptureToolbar&) = delete;
    CaptureToolbar& operator=(const CaptureToolbar&) = delete;

    bool Show(HWND owner, POINT anchorScreenPosition, COLORREF color);
    void Hide();
    void SetColor(COLORREF color);
    void AttachTooltip(HWND tooltip);
    void AttachColorButton(HWND button);
    void AttachArrowButton(HWND button);
    void AttachFrameButton(HWND button);
    void AttachTextButton(HWND button);
    void AttachBrushButton(HWND button);
    HWND Tooltip() const;
    COLORREF Color() const;

private:
    HWND hwnd_ = nullptr;
    HWND tooltip_ = nullptr;
    HWND colorButton_ = nullptr;
    HWND arrowButton_ = nullptr;
    HWND frameButton_ = nullptr;
    HWND textButton_ = nullptr;
    HWND brushButton_ = nullptr;
    COLORREF color_ = RGB(255, 0, 0);
};
