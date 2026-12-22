#pragma once

#include <d3d11.h>

struct ShaderPipelineSettings
{
    const wchar_t* vertexShaderFile;
    const char* vertexShaderEntryPoint;
    const char* vertexShaderModel;

    const wchar_t* pixelShaderFile;
    const char* pixelShaderEntryPoint;
    const char* pixelShaderModel;

    const D3D11_INPUT_ELEMENT_DESC* inputElements;
    unsigned int inputElementCount;

    D3D11_RASTERIZER_DESC rasterizerDesc;
};

class ShaderPipeline
{
public:
    ShaderPipeline();
    ~ShaderPipeline();

    ShaderPipeline(const ShaderPipeline&) = delete;
    ShaderPipeline& operator=(const ShaderPipeline&) = delete;

    bool Initialize(
        ID3D11Device* device,
        const ShaderPipelineSettings& settings);
    static bool CreatePixelShader(
        ID3D11Device* device, const wchar_t* file, const char* entry,
        const char* model, ID3D11PixelShader** shader);
    void Release();

    void Set(ID3D11DeviceContext* deviceContext) const;
    bool IsValid() const;

private:
    ID3D11VertexShader* vertexShader;
    ID3D11PixelShader* pixelShader;
    ID3D11InputLayout* inputLayout;
    ID3D11RasterizerState* rasterizerState;
};
