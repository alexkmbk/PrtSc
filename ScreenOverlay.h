#pragma once

#include <windows.h>

class ScreenOverlay
{
public:
    bool Show(HINSTANCE instance, HWND notificationWindow);
    void Close();

private:
    HWND hwnd_ = nullptr;
};
