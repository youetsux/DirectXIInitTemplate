#pragma once

#include <d3d11.h>
#include <cstring>

enum class BufferUpdateMode
{
    Default,
    Dynamic
};

template<class T>
class ConstantBuffer
{
public:
    ConstantBuffer()
    {
        buffer = nullptr;
        updateMode = BufferUpdateMode::Default;
    }

    ~ConstantBuffer()
    {
        Release();
    }

    ConstantBuffer(const ConstantBuffer&) = delete;
    ConstantBuffer& operator=(const ConstantBuffer&) = delete;

    bool Initialize(
        ID3D11Device* device,
        BufferUpdateMode newUpdateMode = BufferUpdateMode::Default)
    {
        Release();

        static_assert(
            sizeof(T) % 16 == 0,
            "定数バッファのデータサイズは16バイト単位にしてください。"
        );

        if (device == nullptr)
        {
            return false;
        }

        updateMode = newUpdateMode;

        D3D11_BUFFER_DESC bufferDesc = {};
        bufferDesc.ByteWidth = sizeof(T);
        bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

        if (updateMode == BufferUpdateMode::Default)
        {
            bufferDesc.Usage = D3D11_USAGE_DEFAULT;
        }
        else if (updateMode == BufferUpdateMode::Dynamic)
        {
            bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
            bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        }
        else
        {
            return false;
        }

        HRESULT result = device->CreateBuffer(
            &bufferDesc,
            nullptr,
            &buffer
        );

        if (FAILED(result))
        {
            Release();
            return false;
        }

        return true;
    }

    void Release()
    {
        if (buffer != nullptr)
        {
            buffer->Release();
            buffer = nullptr;
        }
    }

    bool Update(
        ID3D11DeviceContext* deviceContext,
        const T& data)
    {
        if (deviceContext == nullptr || buffer == nullptr)
        {
            return false;
        }

        if (updateMode == BufferUpdateMode::Default)
        {
            deviceContext->UpdateSubresource(
                buffer,
                0,
                nullptr,
                &data,
                0,
                0
            );
        }
        else if (updateMode == BufferUpdateMode::Dynamic)
        {
            D3D11_MAPPED_SUBRESOURCE mappedBuffer = {};
            HRESULT result = deviceContext->Map(
                buffer,
                0,
                D3D11_MAP_WRITE_DISCARD,
                0,
                &mappedBuffer
            );

            if (FAILED(result))
            {
                return false;
            }

            std::memcpy(
                mappedBuffer.pData,
                &data,
                sizeof(T)
            );
            deviceContext->Unmap(buffer, 0);
        }
        else
        {
            return false;
        }

        return true;
    }

    void SetVertexShader(
        ID3D11DeviceContext* deviceContext,
        unsigned int slot) const
    {
        if (deviceContext == nullptr || buffer == nullptr)
        {
            return;
        }

        ID3D11Buffer* currentBuffer = buffer;
        deviceContext->VSSetConstantBuffers(
            slot,
            1,
            &currentBuffer
        );
    }

    void SetPixelShader(
        ID3D11DeviceContext* deviceContext,
        unsigned int slot) const
    {
        if (deviceContext == nullptr || buffer == nullptr)
        {
            return;
        }

        ID3D11Buffer* currentBuffer = buffer;
        deviceContext->PSSetConstantBuffers(
            slot,
            1,
            &currentBuffer
        );
    }

    bool IsValid() const
    {
        if (buffer == nullptr)
        {
            return false;
        }

        return true;
    }

private:
    ID3D11Buffer* buffer;
    BufferUpdateMode updateMode;
};
