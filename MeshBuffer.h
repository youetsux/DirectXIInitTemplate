#pragma once

#include <d3d11.h>

struct MeshBufferSettings
{
    const void* vertices;
    unsigned int vertexStride;
    unsigned int vertexCount;

    const void* indices;
    unsigned int indexCount;
    DXGI_FORMAT indexFormat;

    D3D11_PRIMITIVE_TOPOLOGY primitiveTopology;
    bool dynamicVertexBuffer;
};

class MeshBuffer
{
public:
    MeshBuffer();
    ~MeshBuffer();

    MeshBuffer(const MeshBuffer&) = delete;
    MeshBuffer& operator=(const MeshBuffer&) = delete;

    bool Initialize(
        ID3D11Device* device,
        const MeshBufferSettings& settings);
    void Release();

    bool UpdateVertices(
        ID3D11DeviceContext* deviceContext,
        const void* vertices,
        unsigned int vertexCount);
    void Draw(ID3D11DeviceContext* deviceContext) const;

    bool IsValid() const;

private:
    ID3D11Buffer* vertexBuffer;
    ID3D11Buffer* indexBuffer;
    unsigned int vertexStride;
    unsigned int vertexCount;
    unsigned int indexCount;
    DXGI_FORMAT indexFormat;
    D3D11_PRIMITIVE_TOPOLOGY primitiveTopology;
    bool dynamicVertexBuffer;
};
