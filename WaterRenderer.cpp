#include "pch.h"
#include "WaterRenderer.h"

#include "Direct3D.h"
#include "WaterSurface.h"

#include <d3dcompiler.h>
#include <cstring>

namespace
{
    struct SceneConstants
    {
        DirectX::SimpleMath::Matrix viewProjection;
    };

    struct WaterConstants
    {
        DirectX::SimpleMath::Vector4 color;
        DirectX::SimpleMath::Matrix world;
    };

    ID3D11Buffer* vertexBuffer = nullptr;
    ID3D11Buffer* indexBuffer = nullptr;
    ID3D11Buffer* sceneConstantBuffer = nullptr;
    ID3D11Buffer* waterConstantBuffer = nullptr;
    ID3D11VertexShader* vertexShader = nullptr;
    ID3D11PixelShader* pixelShader = nullptr;
    ID3D11InputLayout* inputLayout = nullptr;
    ID3D11RasterizerState* rasterizerState = nullptr;
    ID3D11ShaderResourceView* waterTexture = nullptr;
    ID3D11SamplerState* samplerState = nullptr;
    unsigned int indexCount = 0;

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

    bool CreateWaterTexture(ID3D11Device* device)
    {
        const unsigned int textureWidth = 64;
        const unsigned int textureHeight = 64;
        unsigned int pixels[textureWidth * textureHeight] = {};

        for (unsigned int y = 0; y < textureHeight; y++)
        {
            for (unsigned int x = 0; x < textureWidth; x++)
            {
                bool isLightColor =
                    ((x / 32) + (y / 32)) % 2 == 0;

                unsigned int red = 18;
                unsigned int green = 95;
                unsigned int blue = 155;

                if (isLightColor)
                {
                    red = 25;
                    green = 135;
                    blue = 190;
                }

                pixels[y * textureWidth + x] =
                    red |
                    (green << 8) |
                    (blue << 16) |
                    (255u << 24);
            }
        }

        D3D11_TEXTURE2D_DESC textureDesc = {};
        textureDesc.Width = textureWidth;
        textureDesc.Height = textureHeight;
        textureDesc.MipLevels = 1;
        textureDesc.ArraySize = 1;
        textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        textureDesc.SampleDesc.Count = 1;
        textureDesc.Usage = D3D11_USAGE_IMMUTABLE;
        textureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

        D3D11_SUBRESOURCE_DATA textureData = {};
        textureData.pSysMem = pixels;
        textureData.SysMemPitch = textureWidth * sizeof(unsigned int);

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
            &waterTexture
        );

        texture->Release();
        texture = nullptr;

        if (FAILED(result))
        {
            return false;
        }

        D3D11_SAMPLER_DESC samplerDesc = {};
        samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
        samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
        samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
        samplerDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
        samplerDesc.MinLOD = 0.0f;
        samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

        result = device->CreateSamplerState(
            &samplerDesc,
            &samplerState
        );

        if (FAILED(result))
        {
            return false;
        }

        return true;
    }

    bool CompileShader(
        const wchar_t* fileName,
        const char* entryPoint,
        const char* shaderModel,
        ID3DBlob** shaderBlob)
    {
        if (shaderBlob == nullptr)
        {
            return false;
        }

        *shaderBlob = nullptr;

        UINT compileFlags = D3DCOMPILE_ENABLE_STRICTNESS;

#if defined(_DEBUG)
        compileFlags |= D3DCOMPILE_DEBUG;
        compileFlags |= D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

        ID3DBlob* errorBlob = nullptr;
        HRESULT result = D3DCompileFromFile(
            fileName,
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

bool WaterRenderer::Initialize(const WaterSurface& waterSurface)
{
    Release();

    ID3D11Device* device = Direct3D::GetDevice();

    if (device == nullptr || !waterSurface.IsValid())
    {
        return false;
    }

    D3D11_BUFFER_DESC vertexBufferDesc = {};
    vertexBufferDesc.ByteWidth = static_cast<UINT>(
        sizeof(WaterVertex) * waterSurface.GetVertexCount()
    );
    vertexBufferDesc.Usage = D3D11_USAGE_DYNAMIC;
    vertexBufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vertexBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    D3D11_SUBRESOURCE_DATA vertexData = {};
    vertexData.pSysMem = waterSurface.GetVertices();

    HRESULT result = device->CreateBuffer(
        &vertexBufferDesc,
        &vertexData,
        &vertexBuffer
    );

    if (FAILED(result))
    {
        Release();
        return false;
    }

    D3D11_BUFFER_DESC indexBufferDesc = {};
    indexBufferDesc.ByteWidth = static_cast<UINT>(
        sizeof(unsigned int) * waterSurface.GetIndexCount()
    );
    indexBufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
    indexBufferDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;

    D3D11_SUBRESOURCE_DATA indexData = {};
    indexData.pSysMem = waterSurface.GetIndices();

    result = device->CreateBuffer(
        &indexBufferDesc,
        &indexData,
        &indexBuffer
    );

    if (FAILED(result))
    {
        Release();
        return false;
    }

    wchar_t vertexShaderPath[MAX_PATH] = {};

    if (!CreateShaderFilePath(
        L"WaterVS.hlsl",
        vertexShaderPath,
        MAX_PATH))
    {
        Release();
        return false;
    }

    ID3DBlob* vertexShaderBlob = nullptr;

    if (!CompileShader(
        vertexShaderPath,
        "VSMain",
        "vs_5_0",
        &vertexShaderBlob))
    {
        Release();
        return false;
    }

    result = device->CreateVertexShader(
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

    D3D11_INPUT_ELEMENT_DESC inputElements[] =
    {
        {
            "POSITION",
            0,
            DXGI_FORMAT_R32G32B32_FLOAT,
            0,
            0,
            D3D11_INPUT_PER_VERTEX_DATA,
            0
        },
        {
            "NORMAL",
            0,
            DXGI_FORMAT_R32G32B32_FLOAT,
            0,
            D3D11_APPEND_ALIGNED_ELEMENT,
            D3D11_INPUT_PER_VERTEX_DATA,
            0
        },
        {
            "TEXCOORD",
            0,
            DXGI_FORMAT_R32G32_FLOAT,
            0,
            D3D11_APPEND_ALIGNED_ELEMENT,
            D3D11_INPUT_PER_VERTEX_DATA,
            0
        }
    };

    result = device->CreateInputLayout(
        inputElements,
        3,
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

    wchar_t pixelShaderPath[MAX_PATH] = {};

    if (!CreateShaderFilePath(
        L"WaterPS.hlsl",
        pixelShaderPath,
        MAX_PATH))
    {
        Release();
        return false;
    }

    ID3DBlob* pixelShaderBlob = nullptr;

    if (!CompileShader(
        pixelShaderPath,
        "PSMain",
        "ps_5_0",
        &pixelShaderBlob))
    {
        Release();
        return false;
    }

    result = device->CreatePixelShader(
        pixelShaderBlob->GetBufferPointer(),
        pixelShaderBlob->GetBufferSize(),
        nullptr,
        &pixelShader
    );

    pixelShaderBlob->Release();
    pixelShaderBlob = nullptr;

    if (FAILED(result))
    {
        Release();
        return false;
    }

    if (!CreateWaterTexture(device))
    {
        Release();
        return false;
    }

    D3D11_BUFFER_DESC sceneConstantBufferDesc = {};
    sceneConstantBufferDesc.ByteWidth = sizeof(SceneConstants);
    sceneConstantBufferDesc.Usage = D3D11_USAGE_DEFAULT;
    sceneConstantBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

    result = device->CreateBuffer(
        &sceneConstantBufferDesc,
        nullptr,
        &sceneConstantBuffer
    );

    if (FAILED(result))
    {
        Release();
        return false;
    }

    D3D11_BUFFER_DESC waterConstantBufferDesc = {};
    waterConstantBufferDesc.ByteWidth = sizeof(WaterConstants);
    waterConstantBufferDesc.Usage = D3D11_USAGE_DEFAULT;
    waterConstantBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

    result = device->CreateBuffer(
        &waterConstantBufferDesc,
        nullptr,
        &waterConstantBuffer
    );

    if (FAILED(result))
    {
        Release();
        return false;
    }

    D3D11_RASTERIZER_DESC rasterizerDesc = {};
    rasterizerDesc.FillMode = D3D11_FILL_SOLID;
    rasterizerDesc.CullMode = D3D11_CULL_NONE;
    rasterizerDesc.DepthClipEnable = TRUE;

    result = device->CreateRasterizerState(
        &rasterizerDesc,
        &rasterizerState
    );

    if (FAILED(result))
    {
        Release();
        return false;
    }

    indexCount = waterSurface.GetIndexCount();

    return true;
}

void WaterRenderer::Release()
{
    if (samplerState != nullptr)
    {
        samplerState->Release();
        samplerState = nullptr;
    }

    if (waterTexture != nullptr)
    {
        waterTexture->Release();
        waterTexture = nullptr;
    }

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

    if (waterConstantBuffer != nullptr)
    {
        waterConstantBuffer->Release();
        waterConstantBuffer = nullptr;
    }

    if (sceneConstantBuffer != nullptr)
    {
        sceneConstantBuffer->Release();
        sceneConstantBuffer = nullptr;
    }

    if (indexBuffer != nullptr)
    {
        indexBuffer->Release();
        indexBuffer = nullptr;
    }

    if (vertexBuffer != nullptr)
    {
        vertexBuffer->Release();
        vertexBuffer = nullptr;
    }

    indexCount = 0;
}

void WaterRenderer::Draw(const WaterSurface& waterSurface)
{
    ID3D11DeviceContext* deviceContext = Direct3D::GetContext();

    if (deviceContext == nullptr)
    {
        return;
    }

    D3D11_MAPPED_SUBRESOURCE mappedVertexBuffer = {};
    HRESULT result = deviceContext->Map(
        vertexBuffer,
        0,
        D3D11_MAP_WRITE_DISCARD,
        0,
        &mappedVertexBuffer
    );

    if (FAILED(result))
    {
        return;
    }

    std::memcpy(
        mappedVertexBuffer.pData,
        waterSurface.GetVertices(),
        sizeof(WaterVertex) * waterSurface.GetVertexCount()
    );
    deviceContext->Unmap(vertexBuffer, 0);

    using DirectX::SimpleMath::Matrix;
    using DirectX::SimpleMath::Vector3;

    Matrix view = Matrix::CreateLookAt(
        Vector3(0.0f, 5.0f, 7.0f),
        Vector3::Zero,
        Vector3::UnitY
    );
    Matrix projection = Matrix::CreatePerspectiveFieldOfView(
        DirectX::XMConvertToRadians(45.0f),
        4.0f / 3.0f,
        0.1f,
        100.0f
    );

    SceneConstants sceneConstants = {};
    sceneConstants.viewProjection = view * projection;

    WaterConstants waterConstants = {};
    waterConstants.color = DirectX::SimpleMath::Vector4(
        0.75f,
        0.95f,
        1.0f,
        1.0f
    );
    waterConstants.world = waterSurface.GetWorld();

    deviceContext->UpdateSubresource(
        sceneConstantBuffer,
        0,
        nullptr,
        &sceneConstants,
        0,
        0
    );
    deviceContext->UpdateSubresource(
        waterConstantBuffer,
        0,
        nullptr,
        &waterConstants,
        0,
        0
    );

    UINT stride = sizeof(WaterVertex);
    UINT offset = 0;

    deviceContext->IASetInputLayout(inputLayout);
    deviceContext->IASetVertexBuffers(
        0,
        1,
        &vertexBuffer,
        &stride,
        &offset
    );
    deviceContext->IASetIndexBuffer(
        indexBuffer,
        DXGI_FORMAT_R32_UINT,
        0
    );
    deviceContext->IASetPrimitiveTopology(
        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST
    );

    deviceContext->VSSetShader(vertexShader, nullptr, 0);
    deviceContext->VSSetConstantBuffers(0, 1, &sceneConstantBuffer);
    deviceContext->VSSetConstantBuffers(1, 1, &waterConstantBuffer);

    deviceContext->PSSetShader(pixelShader, nullptr, 0);
    deviceContext->PSSetConstantBuffers(1, 1, &waterConstantBuffer);
    deviceContext->PSSetShaderResources(0, 1, &waterTexture);
    deviceContext->PSSetSamplers(0, 1, &samplerState);

    deviceContext->RSSetState(rasterizerState);
    deviceContext->DrawIndexed(indexCount, 0, 0);

    ID3D11ShaderResourceView* emptyShaderResourceView = nullptr;
    deviceContext->PSSetShaderResources(0, 1, &emptyShaderResourceView);
    deviceContext->RSSetState(nullptr);
}
