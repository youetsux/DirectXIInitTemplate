#pragma once
#include <Windows.h>
#include <GameInput.h>
#include <DirectXMath.h>

namespace Input
{
    bool Initialize(HWND hWnd);
    void Update();
    void Release();

    namespace Key
    {
        bool IsPressed(int keyCode); // 押している間（例：VK_SPACE）
        bool IsDown(int keyCode);    // 押した瞬間
        bool IsUp(int keyCode);      // 離した瞬間
    }

    namespace Mouse
    {
        // 例：GameInputMouseLeftButton
        bool IsPressed(GameInputMouseButtons button);
        bool IsDown(GameInputMouseButtons button);
        bool IsUp(GameInputMouseButtons button);

        // ゲーム画面内の位置（左上が原点、zは0）
        DirectX::XMFLOAT3 GetPosition();

        // 前回からの移動量（x、y）と縦ホイールの回転量（z）
        DirectX::XMFLOAT3 GetMove();
    }
}
namespace Input::Mouse
{
    constexpr auto LEFT = GameInputMouseLeftButton;
    constexpr auto RIGHT = GameInputMouseRightButton;
    constexpr auto MIDDLE = GameInputMouseMiddleButton;
    constexpr auto X1 = GameInputMouseButton4;
    constexpr auto X2 = GameInputMouseButton5;
}
namespace Input::Pad
{
    constexpr int MAX_COUNT = 4;
    constexpr auto A = GameInputGamepadA;
    constexpr auto B = GameInputGamepadB;
    constexpr auto X = GameInputGamepadX;
    constexpr auto Y = GameInputGamepadY;
    constexpr auto LB = GameInputGamepadLeftShoulder;
    constexpr auto RB = GameInputGamepadRightShoulder;
    constexpr auto UP = GameInputGamepadDPadUp;
    constexpr auto DOWN = GameInputGamepadDPadDown;
    constexpr auto LEFT = GameInputGamepadDPadLeft;
    constexpr auto RIGHT = GameInputGamepadDPadRight;
    constexpr auto MENU = GameInputGamepadMenu;
    constexpr auto VIEW = GameInputGamepadView;
    constexpr auto LS = GameInputGamepadLeftThumbstick;
    constexpr auto RS = GameInputGamepadRightThumbstick;
    int GetCount();
    bool IsConnected(int id = 0);
    bool IsPressed(GameInputGamepadButtons button, int id = 0);
    bool IsDown(GameInputGamepadButtons button, int id = 0);
    bool IsUp(GameInputGamepadButtons button, int id = 0);
    DirectX::XMFLOAT3 GetStickL(int id = 0);
    float GetTriggerL(int id = 0);
    DirectX::XMFLOAT3 GetStickR(int id = 0);
    float GetTriggerR(int id = 0);
}

