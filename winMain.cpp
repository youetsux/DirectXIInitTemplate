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

    WaterGridSettings waterGridSettings =
    {
        32,
        32,
        0.25f
    };
    WaterSurface waterSurface(waterGridSettings);

    if (!WaterRenderer::Initialize(waterSurface))
    {
        Direct3D::Release();
        return -1;
    }

    ULONGLONG previousTime = GetTickCount64();

    while (myWindows::ProcessMessage())
    {
        ULONGLONG currentTime = GetTickCount64();
        float elapsedTime =
            static_cast<float>(currentTime - previousTime) / 1000.0f;
        previousTime = currentTime;

        waterSurface.Update(elapsedTime);

        Direct3D::BeginDraw();

        WaterRenderer::Draw(waterSurface);

        Direct3D::EndDraw();
    }

    WaterRenderer::Release();
    Direct3D::Release();

    return 0;
}
