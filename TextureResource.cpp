#include "pch.h"
#include "TextureResource.h"

TextureResource::TextureResource()
{
    shaderResourceView = nullptr;
    samplerState = nullptr;
}

TextureResource::~TextureResource()
{
    Release();
}

bool TextureResource::Initialize(
    ID3D11Device* device,
    const TextureResourceSettings& settings)
{
    Release();

    if (device == nullptr ||
        settings.pixels == nullptr ||
        settings.width == 0 ||
        settings.height == 0 ||
        settings.rowPitch == 0 ||
        settings.format == DXGI_FORMAT_UNKNOWN)
    {
        return false;
    }

    D3D11_TEXTURE2D_DESC textureDesc = {};
    textureDesc.Width = settings.width;
    textureDesc.Height = settings.height;
    textureDesc.MipLevels = 1;
    textureDesc.ArraySize = 1;
    textureDesc.Format = settings.format;
    textureDesc.SampleDesc.Count = 1;
    textureDesc.Usage = D3D11_USAGE_IMMUTABLE;
    textureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA textureData = {};
    textureData.pSysMem = settings.pixels;
    textureData.SysMemPitch = settings.rowPitch;

    ID3D11Texture2D* texture = nullptr;
    HRESULT result = device->CreateTexture2D(
        &textureDesc,
        &textureData,
        &texture
    );

    if (FAILED(result))
    {
        return false;
    }

    result = device->CreateShaderResourceView(
        texture,
        nullptr,
        &shaderResourceView
    );

    texture->Release();
    texture = nullptr;

    if (FAILED(result))
    {
        Release();
        return false;
    }

    result = device->CreateSamplerState(
        &settings.samplerDesc,
        &samplerState
    );

    if (FAILED(result))
    {
        Release();
        return false;
    }

    return true;
}

void TextureResource::Release()
{
    if (samplerState != nullptr)
    {
        samplerState->Release();
        samplerState = nullptr;
    }

    if (shaderResourceView != nullptr)
    {
        shaderResourceView->Release();
        shaderResourceView = nullptr;
    }
}

void TextureResource::SetPixelShader(
    ID3D11DeviceContext* deviceContext,
    unsigned int textureSlot,
    unsigned int samplerSlot) const
{
    if (deviceContext == nullptr || !IsValid())
    {
        return;
    }

    ID3D11ShaderResourceView* currentShaderResourceView =
        shaderResourceView;
    ID3D11SamplerState* currentSamplerState = samplerState;

    deviceContext->PSSetShaderResources(
        textureSlot,
        1,
        &currentShaderResourceView
    );
    deviceContext->PSSetSamplers(
        samplerSlot,
        1,
        &currentSamplerState
    );
}

void TextureResource::ClearPixelShader(
    ID3D11DeviceContext* deviceContext,
    unsigned int textureSlot) const
{
    if (deviceContext == nullptr)
    {
        return;
    }

    ID3D11ShaderResourceView* emptyShaderResourceView = nullptr;
    deviceContext->PSSetShaderResources(
        textureSlot,
        1,
        &emptyShaderResourceView
    );
}

bool TextureResource::IsValid() const
{
    if (shaderResourceView == nullptr || samplerState == nullptr)
    {
        return false;
    }

    return true;
}
