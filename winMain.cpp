#include "pch.h"
#include "myWindows.h"
#include "Input.h"
#include "Direct3D.h"
#include "WaterSurface.h"
#include "WaterRenderer.h"

#include <algorithm>
#include <cmath>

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
        63,
        63,
        0.125f
    };
    WaterSurface waterSurface(waterGridSettings);

    if (!WaterRenderer::Initialize(waterSurface))
    {
        Direct3D::Release();
        return -1;
    }

    if (!Input::Initialize(myWindows::GetHandle()))
    {
        WaterRenderer::Release();
        Direct3D::Release();
        return -1;
    }

    bool showFresnel = false;
    bool showRipples = true;

    // 原点を中心に、注視点までの距離を保って上下に回り込む。
    DirectX::SimpleMath::Vector3 cameraPosition(0.0f, 5.0f, 7.0f);
    const float cameraDistance = cameraPosition.Length();
    float elevation = std::atan2(cameraPosition.y, cameraPosition.z);
    const float minElevation = DirectX::XMConvertToRadians(5.0f);
    const float maxElevation = DirectX::XMConvertToRadians(85.0f);
    const float rotationSpeed = DirectX::XMConvertToRadians(45.0f);

    ULONGLONG previousTime = GetTickCount64();

    while (myWindows::ProcessMessage())
    {
        ULONGLONG currentTime = GetTickCount64();
        float elapsedTime =
            static_cast<float>(currentTime - previousTime) / 1000.0f;
        previousTime = currentTime;

        Input::Update();

        if (Input::Key::IsDown('F'))
        {
            showFresnel = !showFresnel;
        }

        if (Input::Key::IsDown('R'))
        {
            showRipples = !showRipples;
        }

        float direction = 0.0f;
        if (Input::Key::IsPressed(VK_UP))
        {
            direction += 1.0f;
        }
        if (Input::Key::IsPressed(VK_DOWN))
        {
            direction -= 1.0f;
        }

        if (direction != 0.0f)
        {
            elevation += direction * rotationSpeed * elapsedTime;
            elevation = std::clamp(elevation, minElevation, maxElevation);
            cameraPosition.y = cameraDistance * std::sin(elevation);
            cameraPosition.z = cameraDistance * std::cos(elevation);
        }

        waterSurface.Update(elapsedTime);

        Direct3D::BeginDraw();

        WaterRenderer::Draw(
            waterSurface, cameraPosition, showFresnel, showRipples
        );

        Direct3D::EndDraw();
    }

    Input::Release();
    WaterRenderer::Release();
    Direct3D::Release();

    return 0;
}
