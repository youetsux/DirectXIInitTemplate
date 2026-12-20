#include "pch.h"
#include "WaterSurface.h"

WaterSurface::WaterSurface()
{
    vertices[0].position = DirectX::SimpleMath::Vector3(-4.0f, 0.0f, -4.0f);
    vertices[1].position = DirectX::SimpleMath::Vector3(-4.0f, 0.0f, 4.0f);
    vertices[2].position = DirectX::SimpleMath::Vector3(4.0f, 0.0f, -4.0f);
    vertices[3].position = DirectX::SimpleMath::Vector3(4.0f, 0.0f, 4.0f);

    indices[0] = 0;
    indices[1] = 1;
    indices[2] = 2;
    indices[3] = 2;
    indices[4] = 1;
    indices[5] = 3;

    world = DirectX::SimpleMath::Matrix::Identity;
}

const WaterVertex* WaterSurface::GetVertices() const
{
    return vertices;
}

unsigned int WaterSurface::GetVertexCount() const
{
    return VertexCount;
}

const unsigned short* WaterSurface::GetIndices() const
{
    return indices;
}

unsigned int WaterSurface::GetIndexCount() const
{
    return IndexCount;
}

const DirectX::SimpleMath::Matrix& WaterSurface::GetWorld() const
{
    return world;
}
