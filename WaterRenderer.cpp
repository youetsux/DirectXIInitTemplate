#include "pch.h"
#include "WaterRenderer.h"

#include "Direct3D.h"
#include "WaterSurface.h"

#include <d3dcompiler.h>

namespace
{
    struct SceneConstants
    {
        DirectX::SimpleMath::Matrix viewProjection;
    };

    struct WaterConstants
    {
        DirectX::SimpleMath::Matrix world;
        DirectX::SimpleMath::Vector4 color;
    };

    ID3D11Buffer* vertexBuffer = nullptr;
    ID3D11Buffer* indexBuffer = nullptr;
    ID3D11Buffer* sceneConstantBuffer = nullptr;
    ID3D11Buffer* waterConstantBuffer = nullptr;
    ID3D11VertexShader* vertexShader = nullptr;
    ID3D11PixelShader* pixelShader = nullptr;
    ID3D11InputLayout* inputLayout = nullptr;
    ID3D11RasterizerState* rasterizerState = nullptr;
    unsigned int indexCount = 0;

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

    if (device == nullptr)
    {
        return false;
    }

    D3D11_BUFFER_DESC vertexBufferDesc = {};
    vertexBufferDesc.ByteWidth = static_cast<UINT>(
        sizeof(WaterVertex) * waterSurface.GetVertexCount()
    );
    vertexBufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
    vertexBufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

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
        sizeof(unsigned short) * waterSurface.GetIndexCount()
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

    ID3DBlob* vertexShaderBlob = nullptr;

    if (!CompileShader(
        L"WaterVS.hlsl",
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
        }
    };

    result = device->CreateInputLayout(
        inputElements,
        1,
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

    ID3DBlob* pixelShaderBlob = nullptr;

    if (!CompileShader(
        L"WaterPS.hlsl",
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
    waterConstants.world = waterSurface.GetWorld();
    waterConstants.color = DirectX::SimpleMath::Vector4(
        0.0f,
        0.55f,
        0.8f,
        1.0f
    );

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
        DXGI_FORMAT_R16_UINT,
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

    deviceContext->RSSetState(rasterizerState);
    deviceContext->DrawIndexed(indexCount, 0, 0);
    deviceContext->RSSetState(nullptr);
}
