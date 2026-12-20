#pragma once

#include <d3d11.h>
#include <vector>

class MeshBuffer;
class ShaderPipeline;
class TextureResource;

struct TextureBinding
{
    TextureResource* texture;
    unsigned int textureSlot;
    unsigned int samplerSlot;
};

struct RenderObjectSettings
{
    MeshBuffer* mesh;
    ShaderPipeline* pipeline;
    const TextureBinding* textureBindings;
    unsigned int textureBindingCount;
};

class RenderObject
{
public:
    RenderObject();
    ~RenderObject();

    RenderObject(const RenderObject&) = delete;
    RenderObject& operator=(const RenderObject&) = delete;

    // 描画リソースへの参照をまとめる。各リソース自体は所有しない。
    bool Initialize(const RenderObjectSettings& settings);
    void Reset();

    bool UpdateVertices(
        ID3D11DeviceContext* deviceContext,
        const void* vertices,
        unsigned int vertexCount);
    void Draw(ID3D11DeviceContext* deviceContext) const;

    bool IsValid() const;

private:
    MeshBuffer* mesh;
    ShaderPipeline* pipeline;
    std::vector<TextureBinding> textureBindings;
};
