#include "pch.h"
#include "MeshBuffer.h"

#include <cstring>

MeshBuffer::MeshBuffer()
{
    vertexBuffer = nullptr;
    indexBuffer = nullptr;
    vertexStride = 0;
    vertexCount = 0;
    indexCount = 0;
    indexFormat = DXGI_FORMAT_UNKNOWN;
    primitiveTopology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    dynamicVertexBuffer = false;
}

MeshBuffer::~MeshBuffer()
{
    Release();
}

bool MeshBuffer::Initialize(
    ID3D11Device* device,
    const MeshBufferSettings& settings)
{
    Release();

    if (device == nullptr ||
        settings.vertices == nullptr ||
        settings.vertexStride == 0 ||
        settings.vertexCount == 0 ||
        settings.indices == nullptr ||
        settings.indexCount == 0 ||
        settings.indexFormat == DXGI_FORMAT_UNKNOWN ||
        settings.primitiveTopology == D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED)
    {
        return false;
    }

    D3D11_BUFFER_DESC vertexBufferDesc = {};
    vertexBufferDesc.ByteWidth =
        settings.vertexStride * settings.vertexCount;
    vertexBufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

    if (settings.dynamicVertexBuffer)
    {
        vertexBufferDesc.Usage = D3D11_USAGE_DYNAMIC;
        vertexBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    }
    else
    {
        vertexBufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
    }

    D3D11_SUBRESOURCE_DATA vertexData = {};
    vertexData.pSysMem = settings.vertices;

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

    unsigned int indexSize = 0;

    if (settings.indexFormat == DXGI_FORMAT_R16_UINT)
    {
        indexSize = sizeof(unsigned short);
    }
    else if (settings.indexFormat == DXGI_FORMAT_R32_UINT)
    {
        indexSize = sizeof(unsigned int);
    }
    else
    {
        Release();
        return false;
    }

    D3D11_BUFFER_DESC indexBufferDesc = {};
    indexBufferDesc.ByteWidth = indexSize * settings.indexCount;
    indexBufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
    indexBufferDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;

    D3D11_SUBRESOURCE_DATA indexData = {};
    indexData.pSysMem = settings.indices;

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

    vertexStride = settings.vertexStride;
    vertexCount = settings.vertexCount;
    indexCount = settings.indexCount;
    indexFormat = settings.indexFormat;
    primitiveTopology = settings.primitiveTopology;
    dynamicVertexBuffer = settings.dynamicVertexBuffer;

    return true;
}

void MeshBuffer::Release()
{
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

    vertexStride = 0;
    vertexCount = 0;
    indexCount = 0;
    indexFormat = DXGI_FORMAT_UNKNOWN;
    primitiveTopology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    dynamicVertexBuffer = false;
}

bool MeshBuffer::UpdateVertices(
    ID3D11DeviceContext* deviceContext,
    const void* vertices,
    unsigned int newVertexCount)
{
    if (deviceContext == nullptr ||
        vertices == nullptr ||
        !dynamicVertexBuffer ||
        newVertexCount != vertexCount ||
        vertexBuffer == nullptr)
    {
        return false;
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
        return false;
    }

    std::memcpy(
        mappedVertexBuffer.pData,
        vertices,
        vertexStride * vertexCount
    );
    deviceContext->Unmap(vertexBuffer, 0);

    return true;
}

void MeshBuffer::Draw(ID3D11DeviceContext* deviceContext) const
{
    if (deviceContext == nullptr || !IsValid())
    {
        return;
    }

    UINT stride = vertexStride;
    UINT offset = 0;
    ID3D11Buffer* currentVertexBuffer = vertexBuffer;

    deviceContext->IASetVertexBuffers(
        0,
        1,
        &currentVertexBuffer,
        &stride,
        &offset
    );
    deviceContext->IASetIndexBuffer(
        indexBuffer,
        indexFormat,
        0
    );
    deviceContext->IASetPrimitiveTopology(primitiveTopology);
    deviceContext->DrawIndexed(indexCount, 0, 0);
}

bool MeshBuffer::IsValid() const
{
    if (vertexBuffer == nullptr ||
        indexBuffer == nullptr ||
        vertexStride == 0 ||
        vertexCount == 0 ||
        indexCount == 0)
    {
        return false;
    }

    return true;
}
