#pragma once



namespace myWindows
{
    bool Initialize(int width, int height);
    bool ProcessMessage();

    HWND GetHandle();
}