#pragma once

#include <d3d11.h>

struct TextureResourceSettings
{
    const void* pixels;
    unsigned int width;
    unsigned int height;
    unsigned int rowPitch;
    DXGI_FORMAT format;
    D3D11_SAMPLER_DESC samplerDesc;
};

class TextureResource
{
public:
    TextureResource();
    ~TextureResource();

    TextureResource(const TextureResource&) = delete;
    TextureResource& operator=(const TextureResource&) = delete;

    bool Initialize(
        ID3D11Device* device,
        const TextureResourceSettings& settings);
    void Release();

    void SetPixelShader(
        ID3D11DeviceContext* deviceContext,
        unsigned int textureSlot,
        unsigned int samplerSlot) const;
    void ClearPixelShader(
        ID3D11DeviceContext* deviceContext,
        unsigned int textureSlot) const;

    bool IsValid() const;

private:
    ID3D11ShaderResourceView* shaderResourceView;
    ID3D11SamplerState* samplerState;
};
