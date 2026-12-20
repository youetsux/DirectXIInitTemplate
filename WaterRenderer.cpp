#include "pch.h"
#include "WaterRenderer.h"

#include "Direct3D.h"
#include "ConstantBuffer.h"
#include "MeshBuffer.h"
#include "RenderObject.h"
#include "ShaderPipeline.h"
#include "TextureResource.h"
#include "WaterSurface.h"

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

    MeshBuffer waterMesh;
    ShaderPipeline waterPipeline;
    TextureResource waterTexture;
    RenderObject waterRenderObject;
    ConstantBuffer<SceneConstants> sceneConstantBuffer;
    ConstantBuffer<WaterConstants> waterConstantBuffer;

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

        TextureResourceSettings textureSettings = {};
        textureSettings.pixels = pixels;
        textureSettings.width = textureWidth;
        textureSettings.height = textureHeight;
        textureSettings.rowPitch =
            textureWidth * sizeof(unsigned int);
        textureSettings.format = DXGI_FORMAT_R8G8B8A8_UNORM;
        textureSettings.samplerDesc.Filter =
            D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        textureSettings.samplerDesc.AddressU =
            D3D11_TEXTURE_ADDRESS_WRAP;
        textureSettings.samplerDesc.AddressV =
            D3D11_TEXTURE_ADDRESS_WRAP;
        textureSettings.samplerDesc.AddressW =
            D3D11_TEXTURE_ADDRESS_WRAP;
        textureSettings.samplerDesc.ComparisonFunc =
            D3D11_COMPARISON_NEVER;
        textureSettings.samplerDesc.MinLOD = 0.0f;
        textureSettings.samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

        return waterTexture.Initialize(device, textureSettings);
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

    MeshBufferSettings meshSettings = {};
    meshSettings.vertices = waterSurface.GetVertices();
    meshSettings.vertexStride = sizeof(WaterVertex);
    meshSettings.vertexCount = waterSurface.GetVertexCount();
    meshSettings.indices = waterSurface.GetIndices();
    meshSettings.indexCount = waterSurface.GetIndexCount();
    meshSettings.indexFormat = DXGI_FORMAT_R32_UINT;
    meshSettings.primitiveTopology =
        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
    meshSettings.dynamicVertexBuffer = true;

    if (!waterMesh.Initialize(device, meshSettings))
    {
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

    ShaderPipelineSettings pipelineSettings = {};
    pipelineSettings.vertexShaderFile = L"WaterVS.hlsl";
    pipelineSettings.vertexShaderEntryPoint = "VSMain";
    pipelineSettings.vertexShaderModel = "vs_5_0";
    pipelineSettings.pixelShaderFile = L"WaterPS.hlsl";
    pipelineSettings.pixelShaderEntryPoint = "PSMain";
    pipelineSettings.pixelShaderModel = "ps_5_0";
    pipelineSettings.inputElements = inputElements;
    pipelineSettings.inputElementCount = 3;
    pipelineSettings.rasterizerDesc.FillMode = D3D11_FILL_SOLID;
    pipelineSettings.rasterizerDesc.CullMode = D3D11_CULL_NONE;
    pipelineSettings.rasterizerDesc.DepthClipEnable = TRUE;

    if (!waterPipeline.Initialize(device, pipelineSettings))
    {
        Release();
        return false;
    }

    if (!CreateWaterTexture(device))
    {
        Release();
        return false;
    }

    if (!sceneConstantBuffer.Initialize(device))
    {
        Release();
        return false;
    }

    if (!waterConstantBuffer.Initialize(device))
    {
        Release();
        return false;
    }

    TextureBinding textureBindings[] =
    {
        {
            &waterTexture,
            0,
            0
        }
    };

    RenderObjectSettings renderObjectSettings = {};
    renderObjectSettings.mesh = &waterMesh;
    renderObjectSettings.pipeline = &waterPipeline;
    renderObjectSettings.textureBindings = textureBindings;
    renderObjectSettings.textureBindingCount = 1;

    if (!waterRenderObject.Initialize(renderObjectSettings))
    {
        Release();
        return false;
    }

    return true;
}

void WaterRenderer::Release()
{
    waterRenderObject.Reset();
    waterTexture.Release();
    waterPipeline.Release();
    waterConstantBuffer.Release();
    sceneConstantBuffer.Release();
    waterMesh.Release();
}

void WaterRenderer::Draw(const WaterSurface& waterSurface)
{
    ID3D11DeviceContext* deviceContext = Direct3D::GetContext();

    if (deviceContext == nullptr)
    {
        return;
    }

    if (!waterRenderObject.UpdateVertices(
        deviceContext,
        waterSurface.GetVertices(),
        waterSurface.GetVertexCount()))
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
    waterConstants.color = DirectX::SimpleMath::Vector4(
        0.75f,
        0.95f,
        1.0f,
        1.0f
    );
    waterConstants.world = waterSurface.GetWorld();

    if (!sceneConstantBuffer.Update(deviceContext, sceneConstants) ||
        !waterConstantBuffer.Update(deviceContext, waterConstants))
    {
        return;
    }

    sceneConstantBuffer.SetVertexShader(deviceContext, 0);
    waterConstantBuffer.SetVertexShader(deviceContext, 1);

    waterConstantBuffer.SetPixelShader(deviceContext, 1);
    waterRenderObject.Draw(deviceContext);
}
