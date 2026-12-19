#include "pch.h"
#include "myWindows.h"
#include "Direct3D.h"

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int)
{
    if (!myWindows::Initialize(1024, 768))
    {
        return -1;
    }

    if (!Direct3D::Initialize(myWindows::GetHandle()))
    {
        return -1;
    }

    while (myWindows::ProcessMessage())
    {
        // 今後、ここにゲームの更新処理を書く。

        Direct3D::BeginDraw();

        // 今後、ここに描画処理を書く。

        Direct3D::EndDraw();
    }

    Direct3D::Release();

    return 0;
}