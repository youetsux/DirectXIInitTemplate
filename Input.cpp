#include "pch.h"
#include "Input.h"
#include <array>
#include <mutex>
#include <vector>

#pragma comment(lib, "gameinput.lib")

using namespace DirectX;

namespace
{
    HWND window = nullptr;
    IGameInput* api = nullptr;
}

namespace Input::Key
{
    static std::vector<GameInputKeyState> heldKeys;
    static std::array<bool, 256> currentKeys = {};
    static std::array<bool, 256> previousKeys = {};

    static void Read(bool active)
    {
        // 前回の状態を保存してから、今回の状態を空にする。
        previousKeys = currentKeys;
        currentKeys.fill(false);
        if (!active) return;

        IGameInputReading* reading = nullptr;
        HRESULT hr = api->GetCurrentReading(GameInputKindKeyboard, nullptr, &reading);
        if (FAILED(hr)) return;

        // 押されているキーだけを配列に記録する。
        heldKeys.resize(reading->GetKeyCount());
        if (!heldKeys.empty())
        {
            uint32_t count = reading->GetKeyState(
                (uint32_t)heldKeys.size(), heldKeys.data());

            for (uint32_t i = 0; i < count; ++i)
            {
                int keyCode = heldKeys[i].virtualKey;
                currentKeys[keyCode] = true;
            }
        }
        reading->Release();
    }

    bool IsPressed(int keyCode)
    {
        if (keyCode < 0 || keyCode >= 256) return false;
        return currentKeys[keyCode];
    }

    bool IsDown(int keyCode)
    {
        if (keyCode < 0 || keyCode >= 256) return false;
        return currentKeys[keyCode] && !previousKeys[keyCode];
    }

    bool IsUp(int keyCode)
    {
        if (keyCode < 0 || keyCode >= 256) return false;
        return !currentKeys[keyCode] && previousKeys[keyCode];
    }

    static void Reset()
    {
        currentKeys.fill(false);
        previousKeys.fill(false);
        heldKeys.clear();
    }
}

namespace Input::Mouse
{
    static unsigned int currentButtons = 0;
    static unsigned int previousButtons = 0;
    static XMFLOAT3 mousePos_ = {};
    static XMFLOAT3 mouseMove = {};
    static GameInputMouseState lastMouse = {};
    static bool haveMouse = false;

    static void Read(bool active)
    {
        previousButtons = currentButtons;
        currentButtons = 0;
        mouseMove = {};

        if (!active)
        {
            haveMouse = false;
            return;
        }

        // Windowsから受け取るときだけ、整数座標のPOINTを使う。
        POINT point = {};
        if (GetCursorPos(&point) && ScreenToClient(window, &point))
        {
            // ゲーム画面の左上を原点とする座標をXMFLOAT3で保存する。
            mousePos_ = XMFLOAT3((float)point.x, (float)point.y, 0.0f);
        }

        IGameInputReading* reading = nullptr;
        HRESULT hr = api->GetCurrentReading(GameInputKindMouse, nullptr, &reading);
        if (FAILED(hr))
        {
            haveMouse = false;
            return;
        }

        GameInputMouseState state = {};
        bool result = reading->GetMouseState(&state);
        reading->Release();

        if (!result)
        {
            haveMouse = false;
            return;
        }

        currentButtons = (unsigned int)state.buttons;

        // 初回は基準値だけ保存し、2回目から累積値の差を求める。
        if (haveMouse)
        {
            mouseMove.x = (float)(state.positionX - lastMouse.positionX);
            mouseMove.y = (float)(state.positionY - lastMouse.positionY);
            mouseMove.z = (float)(state.wheelY - lastMouse.wheelY);
        }
        lastMouse = state;
        haveMouse = true;
    }

    bool IsPressed(GameInputMouseButtons button)
    {
        return (currentButtons & button) != 0;
    }

    bool IsDown(GameInputMouseButtons button)
    {
        bool now = (currentButtons & button) != 0;
        bool before = (previousButtons & button) != 0;
        return now && !before;
    }

    bool IsUp(GameInputMouseButtons button)
    {
        bool now = (currentButtons & button) != 0;
        bool before = (previousButtons & button) != 0;
        return !now && before;
    }

    XMFLOAT3 GetPosition()
    {
        return mousePos_;
    }

    XMFLOAT3 GetMove()
    {
        return mouseMove;
    }

    static void Reset()
    {
        currentButtons = 0;
        previousButtons = 0;
        mouseMove = {};
        mousePos_ = {};
        lastMouse = {};
        haveMouse = false;
    }
}

namespace Input::Pad
{
    static IGameInputDevice* devices[MAX_COUNT] = {};
    static GameInputGamepadState current[MAX_COUNT] = {};
    static GameInputGamepadState previous[MAX_COUNT] = {};
    static bool changed[MAX_COUNT] = {};
    static std::mutex deviceMutex;
    static GameInputCallbackToken token = {};
    static bool registered = false;

    static void CALLBACK DeviceChanged(GameInputCallbackToken, void*, IGameInputDevice* device,
        uint64_t, GameInputDeviceStatus status, GameInputDeviceStatus)
    {
        std::lock_guard<std::mutex> lock(deviceMutex);
        for (int i = 0; i < MAX_COUNT; ++i)
        {
            if (devices[i] != device) continue;
            if ((status & GameInputDeviceConnected) == 0)
            {
                devices[i]->Release();
                devices[i] = nullptr;
                changed[i] = true;
            }
            return;
        }
        if ((status & GameInputDeviceConnected) == 0) return;
        // 新しく接続された機器を空いている番号に登録する。
        for (int i = 0; i < MAX_COUNT; ++i)
        {
            if (devices[i] != nullptr) continue;
            device->AddRef();
            devices[i] = device;
            changed[i] = true;
            return;
        }
    }

    static bool Initialize()
    {
        HRESULT hr = api->RegisterDeviceCallback(nullptr, GameInputKindGamepad,
            GameInputDeviceConnected, GameInputBlockingEnumeration, nullptr, DeviceChanged, &token);
        registered = SUCCEEDED(hr);
        return registered;
    }

    static void Read(bool active)
    {
        std::lock_guard<std::mutex> lock(deviceMutex);
        for (int i = 0; i < MAX_COUNT; ++i)
        {
            previous[i] = current[i];
            current[i] = {};
            if (changed[i] || !active)
            {
                previous[i] = {};
                changed[i] = false;
            }
            if (!active || devices[i] == nullptr) continue;
            IGameInputReading* reading = nullptr;
            HRESULT hr = api->GetCurrentReading(GameInputKindGamepad, devices[i], &reading);
            if (FAILED(hr)) continue;
            reading->GetGamepadState(&current[i]);
            reading->Release();
        }
    }

    static void Reset()
    {
        if (registered)
        {
            api->UnregisterCallback(token, UINT64_MAX);
            registered = false;
        }
        for (int i = 0; i < MAX_COUNT; ++i)
        {
            if (devices[i] != nullptr)
            {
                devices[i]->Release();
                devices[i] = nullptr;
            }
            current[i] = {};
            previous[i] = {};
            changed[i] = false;
        }
    }

    int GetCount()
    {
        std::lock_guard<std::mutex> lock(deviceMutex);
        int count = 0;
        for (int i = 0; i < MAX_COUNT; ++i)
        {
            if (devices[i] != nullptr) ++count;
        }
        return count;
    }

    bool IsConnected(int id)
    {
        if (id < 0 || id >= MAX_COUNT) return false;
        std::lock_guard<std::mutex> lock(deviceMutex);
        return devices[id] != nullptr;
    }

    bool IsPressed(GameInputGamepadButtons button, int id)
    {
        if (id < 0 || id >= MAX_COUNT) return false;
        bool now = (current[id].buttons & button) != 0;
        return now;
    }

    bool IsDown(GameInputGamepadButtons button, int id)
    {
        if (id < 0 || id >= MAX_COUNT) return false;
        bool now = (current[id].buttons & button) != 0;
        bool before = (previous[id].buttons & button) != 0;
        return now && !before;
    }

    bool IsUp(GameInputGamepadButtons button, int id)
    {
        if (id < 0 || id >= MAX_COUNT) return false;
        bool now = (current[id].buttons & button) != 0;
        bool before = (previous[id].buttons & button) != 0;
        return !now && before;
    }

    XMFLOAT3 GetStickL(int id)
    {
        if (id < 0 || id >= MAX_COUNT) return {};
        float x = current[id].leftThumbstickX;
        float y = current[id].leftThumbstickY;
        if (x * x + y * y < 0.2f * 0.2f) return {};
        return XMFLOAT3(x, y, 0);
    }

    float GetTriggerL(int id)
    {
        if (id < 0 || id >= MAX_COUNT) return 0;
        return current[id].leftTrigger;
    }

    XMFLOAT3 GetStickR(int id)
    {
        if (id < 0 || id >= MAX_COUNT) return {};
        float x = current[id].rightThumbstickX;
        float y = current[id].rightThumbstickY;
        if (x * x + y * y < 0.2f * 0.2f) return {};
        return XMFLOAT3(x, y, 0);
    }

    float GetTriggerR(int id)
    {
        if (id < 0 || id >= MAX_COUNT) return 0;
        return current[id].rightTrigger;
    }
}

bool Input::Initialize(HWND hWnd)
{
    Input::Release();
    window = hWnd;
    HRESULT hr = GameInputCreate(&api);
    if (FAILED(hr))
    {
        Input::Release();
        return false;
    }
    if (!Pad::Initialize())
    {
        Input::Release();
        return false;
    }
    return true;
}

void Input::Update()
{
    bool active = api != nullptr && GetForegroundWindow() == window;
    Key::Read(active);
    Mouse::Read(active);
    Pad::Read(active);
}

void Input::Release()
{
    Key::Reset();
    Mouse::Reset();
    Pad::Reset();

    if (api)
    {
        api->Release();
        api = nullptr;
    }
    window = nullptr;
}
