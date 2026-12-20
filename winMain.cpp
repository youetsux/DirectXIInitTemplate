#include "pch.h"
#include "myWindows.h"
#include "Direct3D.h"
#include "WaterSurface.h"
#include "WaterRenderer.h"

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

    WaterSurface waterSurface;

    if (!WaterRenderer::Initialize(waterSurface))
    {
        Direct3D::Release();
        return -1;
    }

    while (myWindows::ProcessMessage())
    {
        // 今後、ここにゲームの更新処理を書く。

        Direct3D::BeginDraw();

        WaterRenderer::Draw(waterSurface);

        Direct3D::EndDraw();
    }

    WaterRenderer::Release();
    Direct3D::Release();

    return 0;
}
