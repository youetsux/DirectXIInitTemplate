#include "pch.h"
#include "Direct3D.h"

namespace
{
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* deviceContext = nullptr;
    IDXGISwapChain* swapChain = nullptr;
    ID3D11RenderTargetView* renderTargetView = nullptr;
    ID3D11DepthStencilView* depthStencilView = nullptr;
    D3D11_VIEWPORT viewport = {};
}

bool Direct3D::Initialize(HWND hWnd)
{
    if (hWnd == nullptr)
    {
        return false;
    }

    RECT clientRect = {};

    if (!GetClientRect(hWnd, &clientRect))
    {
        return false;
    }

    UINT width = static_cast<UINT>(clientRect.right - clientRect.left);
    UINT height = static_cast<UINT>(clientRect.bottom - clientRect.top);

    if (width == 0 || height == 0)
    {
        return false;
    }

    DXGI_SWAP_CHAIN_DESC swapChainDesc = {
        .BufferDesc = {
            .Width = width,
            .Height = height,
            .Format = DXGI_FORMAT_R8G8B8A8_UNORM
        },
        .SampleDesc = {
            .Count = 1
        },
        .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT,
        .BufferCount = 1,
        .OutputWindow = hWnd,
        .Windowed = TRUE,
        .SwapEffect = DXGI_SWAP_EFFECT_DISCARD
    };

    HRESULT result = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        0,
        nullptr,
        0,
        D3D11_SDK_VERSION,
        &swapChainDesc,
        &swapChain,
        &device,
        nullptr,
        &deviceContext
    );

    if (FAILED(result))
    {
        Release();
        return false;
    }

    ID3D11Texture2D* backBuffer = nullptr;
    result = swapChain->GetBuffer(
        0,
        __uuidof(ID3D11Texture2D),
        reinterpret_cast<void**>(&backBuffer)
    );

    if (FAILED(result))
    {
        Release();
        return false;
    }

    result = device->CreateRenderTargetView(
        backBuffer,
        nullptr,
        &renderTargetView
    );
    backBuffer->Release();
    backBuffer = nullptr;

    if (FAILED(result))
    {
        Release();
        return false;
    }

    D3D11_TEXTURE2D_DESC depthBufferDesc = {
        .Width = width,
        .Height = height,
        .MipLevels = 1,
        .ArraySize = 1,
        .Format = DXGI_FORMAT_D24_UNORM_S8_UINT,
        .SampleDesc = {
            .Count = 1
        }
    };

    depthBufferDesc.Usage = D3D11_USAGE_DEFAULT;
    depthBufferDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    ID3D11Texture2D* depthBuffer = nullptr;
    result = device->CreateTexture2D(
        &depthBufferDesc,
        nullptr,
        &depthBuffer
    );

    if (FAILED(result))
    {
        Release();
        return false;
    }

    result = device->CreateDepthStencilView(
        depthBuffer,
        nullptr,
        &depthStencilView
    );
    depthBuffer->Release();
    depthBuffer = nullptr;

    if (FAILED(result))
    {
        Release();
        return false;
    }
    viewport = { 
        .TopLeftX = 0.0f,
        .TopLeftY = 0.0f,
        .Width = static_cast<FLOAT>(width),
        .Height = static_cast<FLOAT>(height),
        .MinDepth = 0.0f,
        .MaxDepth = 1.0f
    };
    
    return true;
}

void Direct3D::Release()
{
    if (deviceContext != nullptr)
    {
        deviceContext->ClearState();
    }

    if (depthStencilView != nullptr)
    {
        depthStencilView->Release();
        depthStencilView = nullptr;
    }

    if (renderTargetView != nullptr)
    {
        renderTargetView->Release();
        renderTargetView = nullptr;
    }

    if (swapChain != nullptr)
    {
        swapChain->Release();
        swapChain = nullptr;
    }

    if (deviceContext != nullptr)
    {
        deviceContext->Release();
        deviceContext = nullptr;
    }

    if (device != nullptr)
    {
        device->Release();
        device = nullptr;
    }

    viewport = {};
}

void Direct3D::BeginDraw()
{
    const float clearColor[4] =
    {
        0.1f,
        0.3f,
        0.5f,
        1.0f
    };

    deviceContext->OMSetRenderTargets(
        1,
        &renderTargetView,
        depthStencilView
    );
    deviceContext->RSSetViewports(1, &viewport);
    deviceContext->ClearRenderTargetView(renderTargetView, clearColor);
    deviceContext->ClearDepthStencilView(
        depthStencilView,
        D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL,
        1.0f,
        0
    );
}

void Direct3D::EndDraw()
{
    swapChain->Present(1, 0);
}

ID3D11Device* Direct3D::GetDevice()
{
    return device;
}

ID3D11DeviceContext* Direct3D::GetContext()
{
    return deviceContext;
}
