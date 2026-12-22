#include "pch.h"
#include "myWindows.h"
#include "Input.h"
#include "Direct3D.h"
#include "WaterSurface.h"
#include "WaterRenderer.h"

#include <algorithm>
#include <cmath>

static int Run()
{
    if (!myWindows::Initialize(1024, 768))
    {
        return -1;
    }

    if (!Direct3D::Initialize(myWindows::GetHandle()))
    {
        return -1;
    }

    // 元の正方形（62マス）を左右に2枚分ずつ、奥に2枚分延ばす。
    const unsigned int baseCells = 62;
    const unsigned int extraColumnsPerSide = 2 * baseCells;
    const unsigned int extraRows = 2 * baseCells;
    const float cellSize = 0.125f;
    WaterGridSettings waterGridSettings =
    {
        baseCells + 2 * extraColumnsPerSide + 1,
        baseCells + extraRows + 1,
        cellSize,
        -0.5f * extraRows * cellSize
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

    bool showBackground = true;
    bool showHaze = true;
    bool useOceanColor = true;
    bool showFresnel = false;
    bool showRipples = true;
    unsigned int rippleTest = 0;
    bool enableWaveLod = true;
    bool enableDepthFrequency = true;

    // 原点を中心に、注視点までの距離を保って上下に回り込む。
    DirectX::SimpleMath::Vector3 cameraPosition = DirectX::SimpleMath::Vector3::Zero;
    const float cameraDistance = std::sqrt(5.0f * 5.0f + 7.0f * 7.0f);
    float elevation = DirectX::XMConvertToRadians(13.0f);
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

        if (Input::Key::IsDown('C'))
        {
            useOceanColor = !useOceanColor;
        }

        if (Input::Key::IsDown('B'))
        {
            showBackground = !showBackground;
        }

        if (Input::Key::IsDown('H'))
        {
            showHaze = !showHaze;
        }

        if (Input::Key::IsDown('F'))
        {
            showFresnel = !showFresnel;
        }

        if (Input::Key::IsDown('R'))
        {
            showRipples = !showRipples;
        }

        // T: normal -> no filtering -> no filtering or phase -> no phase.
        if (Input::Key::IsDown('T'))
        {
            rippleTest = (rippleTest + 1u) % 4u;
            showRipples = true;
        }

        if (Input::Key::IsDown('L'))
        {
            enableWaveLod = !enableWaveLod;
        }

        if (Input::Key::IsDown('G'))
        {
            enableDepthFrequency = !enableDepthFrequency;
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
        }
        cameraPosition.y = cameraDistance * std::sin(elevation);
        cameraPosition.z = cameraDistance * std::cos(elevation);

        waterSurface.SetWaveLod(cameraPosition, enableWaveLod);
        waterSurface.SetDepthFrequencyEnabled(enableDepthFrequency);
        waterSurface.Update(elapsedTime);

        Direct3D::BeginDraw();

        WaterRenderer::Draw(
            waterSurface, cameraPosition, showFresnel, showRipples, rippleTest,
            showBackground, showHaze, useOceanColor
        );

        Direct3D::EndDraw();
    }

    Input::Release();
    WaterRenderer::Release();
    Direct3D::Release();

    return 0;
}

// WICでPNGを読み込むため、アプリの実行中はCOMを初期化しておく。
int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int)
{
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
    {
        return -1;
    }

    int result = Run();
    CoUninitialize();
    return result;
}
