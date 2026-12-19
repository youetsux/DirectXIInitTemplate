#include "pch.h"
#include "myWindows.h"

#include "myWindows.h"
#include <SimpleMath.h>

namespace
{
    HWND hWnd = nullptr;

    LRESULT CALLBACK WndProc(
        HWND hWnd, UINT msg,
        WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        }

        return DefWindowProcW(
            hWnd, msg, wParam, lParam);
    }


    void CheckDirectXTK()
    {
        // 2. この処理をビルドして実行できれば、DirectXTKのリンク設定は成功。
        DirectX::SimpleMath::Vector3 v1(1.0f, 2.0f, 3.0f);
        DirectX::SimpleMath::Vector3 v2 = DirectX::SimpleMath::Vector3::Transform(
            v1, DirectX::SimpleMath::Matrix::CreateRotationY(1.0f)
        );
    }
}

bool myWindows::Initialize(int width, int height)
{
    HINSTANCE hInstance = GetModuleHandleW(nullptr);

    // ウィンドウクラスの設定
    WNDCLASSEXW wc = {};

    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"myWindowClass";

    // ウィンドウクラスの登録
    if (RegisterClassExW(&wc) == 0)
    {
        return false;
    }

    // クライアント領域のサイズを調整
    RECT rect = { 0, 0, width, height };

    if (!AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE))
    {
        return false;
    }

    // ウィンドウの作成
    hWnd = CreateWindowW(
        wc.lpszClassName,
        L"myGameWin",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        rect.right - rect.left,
        rect.bottom - rect.top,
        nullptr,
        nullptr,
        hInstance,
        nullptr
    );

    if (hWnd == nullptr)
    {
        return false;
    }

    CheckDirectXTK();


    // ウィンドウの表示
    ShowWindow(hWnd, SW_SHOWDEFAULT);
    UpdateWindow(hWnd);

    return true;
}

bool myWindows::ProcessMessage()
{
    MSG msg = {};

    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
    {
        if (msg.message == WM_QUIT)
        {
            return false;
        }

        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return true;
}

HWND myWindows::GetHandle()
{
    return hWnd;
}
