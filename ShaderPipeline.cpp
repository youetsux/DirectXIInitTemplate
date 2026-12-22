#include "pch.h"
#include "ShaderPipeline.h"

#include <d3dcompiler.h>

namespace
{
    bool CreateShaderFilePath(
        const wchar_t* fileName,
        wchar_t* filePath,
        unsigned int filePathCount)
    {
        if (fileName == nullptr ||
            filePath == nullptr ||
            filePathCount == 0)
        {
            return false;
        }

        DWORD pathLength = GetModuleFileNameW(
            nullptr,
            filePath,
            filePathCount
        );

        if (pathLength == 0 || pathLength >= filePathCount)
        {
            return false;
        }

        unsigned int directoryLength = pathLength;

        while (directoryLength > 0)
        {
            wchar_t currentCharacter = filePath[directoryLength - 1];

            if (currentCharacter == L'\\' || currentCharacter == L'/')
            {
                break;
            }

            directoryLength--;
        }

        unsigned int fileNameIndex = 0;

        while (fileName[fileNameIndex] != L'\0')
        {
            if (directoryLength + fileNameIndex + 1 >= filePathCount)
            {
                return false;
            }

            filePath[directoryLength + fileNameIndex] =
                fileName[fileNameIndex];
            fileNameIndex++;
        }

        filePath[directoryLength + fileNameIndex] = L'\0';

        return true;
    }

    bool CompileShader(
        const wchar_t* fileName,
        const char* entryPoint,
        const char* shaderModel,
        ID3DBlob** shaderBlob)
    {
        if (fileName == nullptr ||
            entryPoint == nullptr ||
            shaderModel == nullptr ||
            shaderBlob == nullptr)
        {
            return false;
        }

        *shaderBlob = nullptr;

        wchar_t shaderFilePath[MAX_PATH] = {};

        if (!CreateShaderFilePath(
            fileName,
            shaderFilePath,
            MAX_PATH))
        {
            return false;
        }

        UINT compileFlags = D3DCOMPILE_ENABLE_STRICTNESS;

#if defined(_DEBUG)
        compileFlags |= D3DCOMPILE_DEBUG;
        compileFlags |= D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

        ID3DBlob* errorBlob = nullptr;
        HRESULT result = D3DCompileFromFile(
            shaderFilePath,
            nullptr,
            D3D_COMPILE_STANDARD_FILE_INCLUDE,
            entryPoint,
            shaderModel,
            compileFlags,
            0,
            shaderBlob,
            &errorBlob
        );

        if (errorBlob != nullptr)
        {
            OutputDebugStringA(
                static_cast<const char*>(errorBlob->GetBufferPointer())
            );
            errorBlob->Release();
            errorBlob = nullptr;
        }

        if (FAILED(result))
        {
            return false;
        }

        return true;
    }
}

ShaderPipeline::ShaderPipeline()
{
    vertexShader = nullptr;
    pixelShader = nullptr;
    inputLayout = nullptr;
    rasterizerState = nullptr;
}

ShaderPipeline::~ShaderPipeline()
{
    Release();
}

bool ShaderPipeline::Initialize(
    ID3D11Device* device,
    const ShaderPipelineSettings& settings)
{
    Release();

    if (device == nullptr ||
        settings.vertexShaderFile == nullptr ||
        settings.vertexShaderEntryPoint == nullptr ||
        settings.vertexShaderModel == nullptr ||
        settings.pixelShaderFile == nullptr ||
        settings.pixelShaderEntryPoint == nullptr ||
        settings.pixelShaderModel == nullptr ||
        settings.inputElements == nullptr ||
        settings.inputElementCount == 0)
    {
        return false;
    }

    ID3DBlob* vertexShaderBlob = nullptr;

    if (!CompileShader(
        settings.vertexShaderFile,
        settings.vertexShaderEntryPoint,
        settings.vertexShaderModel,
        &vertexShaderBlob))
    {
        Release();
        return false;
    }

    HRESULT result = device->CreateVertexShader(
        vertexShaderBlob->GetBufferPointer(),
        vertexShaderBlob->GetBufferSize(),
        nullptr,
        &vertexShader
    );

    if (FAILED(result))
    {
        vertexShaderBlob->Release();
        vertexShaderBlob = nullptr;
        Release();
        return false;
    }

    result = device->CreateInputLayout(
        settings.inputElements,
        settings.inputElementCount,
        vertexShaderBlob->GetBufferPointer(),
        vertexShaderBlob->GetBufferSize(),
        &inputLayout
    );

    vertexShaderBlob->Release();
    vertexShaderBlob = nullptr;

    if (FAILED(result))
    {
        Release();
        return false;
    }

    if (!CreatePixelShader(device, settings.pixelShaderFile,
        settings.pixelShaderEntryPoint, settings.pixelShaderModel, &pixelShader))
    {
        Release();
        return false;
    }
    result = device->CreateRasterizerState(
        &settings.rasterizerDesc,
        &rasterizerState
    );

    if (FAILED(result))
    {
        Release();
        return false;
    }

    return true;
}

void ShaderPipeline::Release()
{
    if (rasterizerState != nullptr)
    {
        rasterizerState->Release();
        rasterizerState = nullptr;
    }

    if (inputLayout != nullptr)
    {
        inputLayout->Release();
        inputLayout = nullptr;
    }

    if (pixelShader != nullptr)
    {
        pixelShader->Release();
        pixelShader = nullptr;
    }

    if (vertexShader != nullptr)
    {
        vertexShader->Release();
        vertexShader = nullptr;
    }
}

void ShaderPipeline::Set(ID3D11DeviceContext* deviceContext) const
{
    if (deviceContext == nullptr || !IsValid())
    {
        return;
    }

    deviceContext->IASetInputLayout(inputLayout);
    deviceContext->VSSetShader(vertexShader, nullptr, 0);
    deviceContext->PSSetShader(pixelShader, nullptr, 0);
    deviceContext->RSSetState(rasterizerState);
}

bool ShaderPipeline::IsValid() const
{
    if (vertexShader == nullptr ||
        pixelShader == nullptr ||
        inputLayout == nullptr ||
        rasterizerState == nullptr)
    {
        return false;
    }

    return true;
}

bool ShaderPipeline::CreatePixelShader(
    ID3D11Device* device, const wchar_t* file, const char* entry,
    const char* model, ID3D11PixelShader** shader)
{
    ID3DBlob* blob = nullptr;
    if (!CompileShader(file, entry, model, &blob))
    {
        return false;
    }
    HRESULT result = device->CreatePixelShader(
        blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, shader);
    blob->Release();
    return SUCCEEDED(result);
}
