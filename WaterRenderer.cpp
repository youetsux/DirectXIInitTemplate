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
        DirectX::SimpleMath::Vector4 cameraPosition;
        DirectX::SimpleMath::Vector4 lightDirection;
    };

    struct WaterConstants
    {
        DirectX::SimpleMath::Vector4 color;
        DirectX::SimpleMath::Matrix world;
        unsigned int showFresnel;
        float waveTime;
        float rippleStrength;
        float padding;
    };

    MeshBuffer seabedMesh;
    ShaderPipeline seabedPipeline;
    RenderObject seabedRenderObject;

    ID3D11BlendState* waterBlendState = nullptr;
    MeshBuffer waterMesh;
    ShaderPipeline waterPipeline;
    TextureResource seabedTexture;
    RenderObject waterRenderObject;
    ConstantBuffer<SceneConstants> sceneConstantBuffer;
    ConstantBuffer<WaterConstants> waterConstantBuffer;

    bool CreateSeabedMesh(ID3D11Device* device, const WaterSurface& waterSurface)
    {
        // 海底には水面の水平変位を適用せず、元の格子の四隅を使う。
        const WaterGridSettings& grid = waterSurface.GetGridSettings();
        const WaterVertex* surface = waterSurface.GetVertices();
        const unsigned int lastX = grid.width - 1;
        const unsigned int lastZ = grid.depth - 1;
        WaterVertex vertices[4] = {};
        for (unsigned int i = 0; i < 4; i++)
        {
            const unsigned int x = (i % 2) * lastX;
            const unsigned int z = (i / 2) * lastZ;
            vertices[i].position = grid.GetPosition(x, z);
            vertices[i].position.y = -0.65f;
            vertices[i].normal = DirectX::SimpleMath::Vector3::UnitY;
            vertices[i].textureCoordinate = surface[z * grid.width + x].textureCoordinate;
        }
        const unsigned int indices[] = { 0, 2, 1, 1, 2, 3 };

        MeshBufferSettings settings = {};
        settings.vertices = vertices;
        settings.vertexStride = sizeof(WaterVertex);
        settings.vertexCount = 4;
        settings.indices = indices;
        settings.indexCount = 6;
        settings.indexFormat = DXGI_FORMAT_R32_UINT;
        settings.primitiveTopology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
        settings.dynamicVertexBuffer = false;
        return seabedMesh.Initialize(device, settings);
    }

    bool CreateWaterBlendState(ID3D11Device* device)
    {
        // 水面の色はシェーダーでアルファ乗算済み。残りの割合だけ海底を透かす。
        D3D11_BLEND_DESC desc = {};
        D3D11_RENDER_TARGET_BLEND_DESC& target = desc.RenderTarget[0];
        target.BlendEnable = TRUE;
        target.SrcBlend = D3D11_BLEND_ONE;
        target.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        target.BlendOp = D3D11_BLEND_OP_ADD;
        target.SrcBlendAlpha = D3D11_BLEND_ONE;
        target.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        target.BlendOpAlpha = D3D11_BLEND_OP_ADD;
        target.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        return SUCCEEDED(device->CreateBlendState(&desc, &waterBlendState));
    }

    bool CreateSeabedTexture(ID3D11Device* device)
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

        return seabedTexture.Initialize(device, textureSettings);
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
    pipelineSettings.rasterizerDesc.CullMode = D3D11_CULL_FRONT;
    pipelineSettings.rasterizerDesc.DepthClipEnable = TRUE;

    if (!waterPipeline.Initialize(device, pipelineSettings))
    {
        Release();
        return false;
    }

    pipelineSettings.pixelShaderEntryPoint = "PSSeabed";
    if (!seabedPipeline.Initialize(device, pipelineSettings) ||
        !CreateSeabedMesh(device, waterSurface) ||
        !CreateSeabedTexture(device) ||
        !CreateWaterBlendState(device))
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
            &seabedTexture,
            0,
            0
        }
    };

    RenderObjectSettings seabedSettings = {};
    seabedSettings.mesh = &seabedMesh;
    seabedSettings.pipeline = &seabedPipeline;
    seabedSettings.textureBindings = textureBindings;
    seabedSettings.textureBindingCount = 1;

    RenderObjectSettings waterSettings = {};
    waterSettings.mesh = &waterMesh;
    waterSettings.pipeline = &waterPipeline;
    if (!seabedRenderObject.Initialize(seabedSettings) ||
        !waterRenderObject.Initialize(waterSettings))
    {
        Release();
        return false;
    }

    return true;
}

void WaterRenderer::Release()
{
    waterRenderObject.Reset();
    seabedRenderObject.Reset();
    if (waterBlendState != nullptr)
    {
        waterBlendState->Release();
        waterBlendState = nullptr;
    }
    seabedPipeline.Release();
    seabedMesh.Release();
    seabedTexture.Release();
    waterPipeline.Release();
    waterConstantBuffer.Release();
    sceneConstantBuffer.Release();
    waterMesh.Release();
}

void WaterRenderer::Draw(
    const WaterSurface& waterSurface,
    const DirectX::SimpleMath::Vector3& cameraPosition,
    bool showFresnel,
    bool showRipples)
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
    using DirectX::SimpleMath::Vector4;

    Matrix view = Matrix::CreateLookAt(
        cameraPosition,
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
    sceneConstants.cameraPosition = Vector4(
        cameraPosition.x, cameraPosition.y, cameraPosition.z, 1.0f
    );
    // 水面から光源へ向かう方向をワールド座標で指定する。
    sceneConstants.lightDirection = Vector4(0.3f, 1.0f, -1.0f, 0.0f);

    WaterConstants waterConstants = {};
    waterConstants.color = Vector4(0.02f, 0.42f, 0.62f, 0.32f);
    waterConstants.showFresnel = static_cast<unsigned int>(showFresnel);
    waterConstants.world = waterSurface.GetWorld();
    waterConstants.waveTime = waterSurface.GetTotalTime();
    if (showRipples)
    {
        waterConstants.rippleStrength = 1.0f;
    }

    if (!sceneConstantBuffer.Update(deviceContext, sceneConstants) ||
        !waterConstantBuffer.Update(deviceContext, waterConstants))
    {
        return;
    }

    sceneConstantBuffer.SetVertexShader(deviceContext, 0);
    waterConstantBuffer.SetVertexShader(deviceContext, 1);

    sceneConstantBuffer.SetPixelShader(deviceContext, 0);
    waterConstantBuffer.SetPixelShader(deviceContext, 1);

    // 不透明な海底を先に描き、その上に半透明の水面を重ねる。
    if (!showFresnel)
    {
        seabedRenderObject.Draw(deviceContext);
        deviceContext->OMSetBlendState(waterBlendState, nullptr, 0xffffffff);
    }
    waterRenderObject.Draw(deviceContext);
    deviceContext->OMSetBlendState(nullptr, nullptr, 0xffffffff);
}
