#include "pch.h"
#include "WaterRenderer.h"

#include "Direct3D.h"
#include "ConstantBuffer.h"
#include "MeshBuffer.h"
#include "RenderObject.h"
#include "ShaderPipeline.h"
#include "TextureResource.h"
#include "WaterSurface.h"

#include <BufferHelpers.h>
#include <SpriteBatch.h>
#include <WICTextureLoader.h>
#include <filesystem>
#include <memory>

#pragma comment(lib, "windowscodecs.lib")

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
        unsigned int useOceanColor;
    };

    ID3D11ShaderResourceView* backgroundTexture = nullptr;
    ID3D11ShaderResourceView* hazeTexture = nullptr;
    std::unique_ptr<DirectX::SpriteBatch> backgroundBatch;
    LONG backgroundWidth = 0;
    LONG backgroundHeight = 0;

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

    // 画像はHLSLと同様、実行ファイルと同じディレクトリに置く。
    bool LoadBackground(ID3D11Device* device)
    {
        wchar_t path[MAX_PATH] = {};
        DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
        if (length == 0 || length >= MAX_PATH)
        {
            return false;
        }
        std::filesystem::path imagePath(path);
        imagePath.replace_filename(L"background_sky.png");

        // 出力先はUNORMなので、PNGの色をそのまま表示する。
        ID3D11Resource* image = nullptr;
        HRESULT result = DirectX::CreateWICTextureFromFileEx(
            device, imagePath.c_str(), 0, D3D11_USAGE_DEFAULT,
            D3D11_BIND_SHADER_RESOURCE, 0, 0, DirectX::WIC_LOADER_IGNORE_SRGB,
            &image, &backgroundTexture
        );
        if (FAILED(result))
        {
            return false;
        }

        D3D11_TEXTURE2D_DESC desc = {};
        static_cast<ID3D11Texture2D*>(image)->GetDesc(&desc);
        image->Release();
        backgroundWidth = static_cast<LONG>(desc.Width);
        backgroundHeight = static_cast<LONG>(desc.Height);
        backgroundBatch = std::make_unique<DirectX::SpriteBatch>(Direct3D::GetContext());
        return true;
    }

    bool CreateHazeTexture(ID3D11Device* device)
    {
        // 水平線で最も濃く、上下の端で透明になる1列のグラデーション。
        const int halfHeight = 64;
        const int height = halfHeight * 2 + 1;
        const float opacity = 0.80f;
        unsigned int pixels[height] = {};
        for (int y = 0; y < height; y++)
        {
            const float t = static_cast<float>(y - halfHeight) / halfHeight;
            const float weight = 1.0f - t * t;
            const float alpha = opacity * weight * weight;

            // SpriteBatchの標準ブレンドに合わせて、色にもアルファを掛ける。
            const unsigned int r = static_cast<unsigned int>(182 * alpha);
            const unsigned int g = static_cast<unsigned int>(208 * alpha);
            const unsigned int b = static_cast<unsigned int>(229 * alpha);
            const unsigned int a = static_cast<unsigned int>(255 * alpha);
            pixels[y] = r | (g << 8) | (b << 16) | (a << 24);
        }

        D3D11_SUBRESOURCE_DATA data = {};
        data.pSysMem = pixels;
        data.SysMemPitch = sizeof(unsigned int);
        return SUCCEEDED(DirectX::CreateTextureFromMemory(
            device, 1, height, DXGI_FORMAT_R8G8B8A8_UNORM, data, nullptr, &hazeTexture
        ));
    }

    void EndSprites(ID3D11DeviceContext* context)
    {
        backgroundBatch->End();

        // SpriteBatchが変更した合成と深度の設定を3D描画用に戻す。
        context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
        context->OMSetDepthStencilState(nullptr, 0);
        ID3D11ShaderResourceView* empty = nullptr;
        context->PSSetShaderResources(0, 1, &empty);
    }

    void DrawBackground(ID3D11DeviceContext* context, LONG width, LONG skyBottom)
    {
        if (skyBottom <= 0)
        {
            return;
        }

        // 画像の縦横比を保ち、雲が見える下側を波の奥に合わせる。
        const LONG scaledHeight = MulDiv(backgroundHeight, width, backgroundWidth);
        const RECT target = { 0, skyBottom - scaledHeight, width, skyBottom };
        backgroundBatch->Begin();
        backgroundBatch->Draw(backgroundTexture, target);
        EndSprites(context);
    }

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

    if (!LoadBackground(device))
    {
        OutputDebugStringW(L"background_sky.png を読み込めないため、単色の背景を使用します。\n");
    }
    else if (!CreateHazeTexture(device))
    {
        OutputDebugStringW(L"水平線の霞を作成できませんでした。\n");
    }

    return true;
}

void WaterRenderer::Release()
{
    backgroundBatch.reset();
    if (hazeTexture != nullptr)
    {
        hazeTexture->Release();
        hazeTexture = nullptr;
    }
    if (backgroundTexture != nullptr)
    {
        backgroundTexture->Release();
        backgroundTexture = nullptr;
    }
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
    bool showRipples,
    bool showBackground,
    bool showHaze,
    bool useOceanColor)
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
    waterConstants.useOceanColor = static_cast<unsigned int>(useOceanColor);
    if (useOceanColor)
    {
        // 深い海は海底が透けない青を基調にする。
        waterConstants.color = Vector4(0.012f, 0.185f, 0.30f, 1.0f);
    }
    else
    {
        waterConstants.color = Vector4(0.02f, 0.42f, 0.62f, 0.32f);
    }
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

    // 背景を先に描画し、続いて3D用の定数バッファを設定する。
    RECT hazeArea = {};
    if (showBackground && !showFresnel && backgroundBatch)
    {
        const Vector3 farEdge = waterSurface.GetGridSettings().GetPosition(0, 0);
        const Vector3 projected = Vector3::Transform(farEdge, sceneConstants.viewProjection);
        D3D11_VIEWPORT viewport = {};
        UINT count = 1;
        deviceContext->RSGetViewports(&count, &viewport);
        const LONG width = static_cast<LONG>(viewport.Width);
        const LONG height = static_cast<LONG>(viewport.Height);
        const LONG edgeY = static_cast<LONG>((1.0f - projected.y) * 0.5f * height);

        // 波の谷で隙間ができないように空を少し下まで描き、霞は水面の奥端に合わせる。
        DrawBackground(deviceContext, width, edgeY + height / 24);
        const LONG radius = height / 32; // 画面高768pxで水平線の上下各24px
        hazeArea = { 0, edgeY - radius, width, edgeY + radius };
    }

    sceneConstantBuffer.SetVertexShader(deviceContext, 0);
    waterConstantBuffer.SetVertexShader(deviceContext, 1);

    sceneConstantBuffer.SetPixelShader(deviceContext, 0);
    waterConstantBuffer.SetPixelShader(deviceContext, 1);

    // 透過表示のときだけ海底を先に描き、半透明の水面を重ねる。
    if (!showFresnel && !useOceanColor)
    {
        seabedRenderObject.Draw(deviceContext);
        deviceContext->OMSetBlendState(waterBlendState, nullptr, 0xffffffff);
    }
    waterRenderObject.Draw(deviceContext);
    deviceContext->OMSetBlendState(nullptr, nullptr, 0xffffffff);

    if (showHaze && hazeTexture != nullptr && hazeArea.bottom > 0)
    {
        backgroundBatch->Begin();
        backgroundBatch->Draw(hazeTexture, hazeArea);
        EndSprites(deviceContext);
    }
}
