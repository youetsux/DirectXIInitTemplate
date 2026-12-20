#include "pch.h"
#include "RenderObject.h"

#include "MeshBuffer.h"
#include "ShaderPipeline.h"
#include "TextureResource.h"

RenderObject::RenderObject()
{
    mesh = nullptr;
    pipeline = nullptr;
}

RenderObject::~RenderObject()
{
    Reset();
}

bool RenderObject::Initialize(const RenderObjectSettings& settings)
{
    Reset();

    if (settings.mesh == nullptr ||
        settings.pipeline == nullptr ||
        !settings.mesh->IsValid() ||
        !settings.pipeline->IsValid())
    {
        return false;
    }

    if (settings.textureBindingCount > 0 &&
        settings.textureBindings == nullptr)
    {
        return false;
    }

    for (unsigned int index = 0;
        index < settings.textureBindingCount;
        index++)
    {
        const TextureBinding& binding =
            settings.textureBindings[index];

        if (binding.texture == nullptr ||
            !binding.texture->IsValid())
        {
            Reset();
            return false;
        }

        textureBindings.push_back(binding);
    }

    mesh = settings.mesh;
    pipeline = settings.pipeline;

    return true;
}

void RenderObject::Reset()
{
    textureBindings.clear();
    pipeline = nullptr;
    mesh = nullptr;
}

bool RenderObject::UpdateVertices(
    ID3D11DeviceContext* deviceContext,
    const void* vertices,
    unsigned int vertexCount)
{
    if (mesh == nullptr)
    {
        return false;
    }

    return mesh->UpdateVertices(
        deviceContext,
        vertices,
        vertexCount
    );
}

void RenderObject::Draw(ID3D11DeviceContext* deviceContext) const
{
    if (deviceContext == nullptr || !IsValid())
    {
        return;
    }

    pipeline->Set(deviceContext);

    for (unsigned int index = 0;
        index < textureBindings.size();
        index++)
    {
        const TextureBinding& binding = textureBindings[index];
        binding.texture->SetPixelShader(
            deviceContext,
            binding.textureSlot,
            binding.samplerSlot
        );
    }

    mesh->Draw(deviceContext);

    for (unsigned int index = 0;
        index < textureBindings.size();
        index++)
    {
        const TextureBinding& binding = textureBindings[index];
        binding.texture->ClearPixelShader(
            deviceContext,
            binding.textureSlot
        );
    }

    deviceContext->RSSetState(nullptr);
}

bool RenderObject::IsValid() const
{
    if (mesh == nullptr ||
        pipeline == nullptr ||
        !mesh->IsValid() ||
        !pipeline->IsValid())
    {
        return false;
    }

    for (unsigned int index = 0;
        index < textureBindings.size();
        index++)
    {
        const TextureBinding& binding = textureBindings[index];

        if (binding.texture == nullptr ||
            !binding.texture->IsValid())
        {
            return false;
        }
    }

    return true;
}
