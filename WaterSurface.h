#pragma once

#include <SimpleMath.h>

struct WaterVertex
{
    DirectX::SimpleMath::Vector3 position;
};

class WaterSurface
{
public:
    WaterSurface();

    const WaterVertex* GetVertices() const;
    unsigned int GetVertexCount() const;

    const unsigned short* GetIndices() const;
    unsigned int GetIndexCount() const;

    const DirectX::SimpleMath::Matrix& GetWorld() const;

private:
    static const unsigned int VertexCount = 4;
    static const unsigned int IndexCount = 6;

    WaterVertex vertices[VertexCount];
    unsigned short indices[IndexCount];
    DirectX::SimpleMath::Matrix world;
};
