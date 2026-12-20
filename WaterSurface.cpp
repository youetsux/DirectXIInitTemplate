#include "pch.h"
#include "WaterSurface.h"

#include <cmath>

WaterSurface::WaterSurface(const WaterGridSettings& settings)
{
    gridSettings = settings;
    world = DirectX::SimpleMath::Matrix::Identity;
    totalTime = 0.0f;

    if (settings.width < 2 ||
        settings.depth < 2 ||
        settings.cellSize <= 0.0f)
    {
        return;
    }

    unsigned int vertexCount = settings.width * settings.depth;
    unsigned int indexCount =
        (settings.width - 1) *
        (settings.depth - 1) *
        6;

    vertices.resize(vertexCount);
    heights.resize(vertexCount);
    indices.reserve(indexCount);

    float gridWidth =
        static_cast<float>(settings.width - 1) * settings.cellSize;
    float gridDepth =
        static_cast<float>(settings.depth - 1) * settings.cellSize;
    float textureRepeat = 8.0f;

    for (unsigned int z = 0; z < settings.depth; z++)
    {
        for (unsigned int x = 0; x < settings.width; x++)
        {
            unsigned int vertexIndex = z * settings.width + x;
            WaterVertex& vertex = vertices[vertexIndex];

            vertex.position = DirectX::SimpleMath::Vector3(
                static_cast<float>(x) * settings.cellSize - gridWidth * 0.5f,
                0.0f,
                static_cast<float>(z) * settings.cellSize - gridDepth * 0.5f
            );
            vertex.normal = DirectX::SimpleMath::Vector3::UnitY;
            vertex.textureCoordinate = DirectX::SimpleMath::Vector2(
                static_cast<float>(x) /
                    static_cast<float>(settings.width - 1) * textureRepeat,
                static_cast<float>(z) /
                    static_cast<float>(settings.depth - 1) * textureRepeat
            );
        }
    }

    for (unsigned int z = 0; z < settings.depth - 1; z++)
    {
        for (unsigned int x = 0; x < settings.width - 1; x++)
        {
            unsigned int topLeft = z * settings.width + x;
            unsigned int topRight = topLeft + 1;
            unsigned int bottomLeft = (z + 1) * settings.width + x;
            unsigned int bottomRight = bottomLeft + 1;

            indices.push_back(topLeft);
            indices.push_back(bottomLeft);
            indices.push_back(topRight);

            indices.push_back(topRight);
            indices.push_back(bottomLeft);
            indices.push_back(bottomRight);
        }
    }

    Update(0.0f);
}

bool WaterSurface::IsValid() const
{
    if (vertices.empty() || indices.empty())
    {
        return false;
    }

    return true;
}

void WaterSurface::Update(float elapsedTime)
{
    if (!IsValid())
    {
        return;
    }

    totalTime += elapsedTime;

    const float waveHeight = 0.35f;
    const float waveNumberX = 1.2f;
    const float waveNumberZ = 0.7f;
    const float waveSpeed = 2.0f;

    for (unsigned int z = 0; z < gridSettings.depth; z++)
    {
        for (unsigned int x = 0; x < gridSettings.width; x++)
        {
            unsigned int vertexIndex = z * gridSettings.width + x;
            WaterVertex& vertex = vertices[vertexIndex];

            float phase =
                vertex.position.x * waveNumberX +
                vertex.position.z * waveNumberZ +
                totalTime * waveSpeed;
            float height = std::sin(phase) * waveHeight;

            heights[vertexIndex] = height;
            vertex.position.y = height;
        }
    }

    for (unsigned int z = 0; z < gridSettings.depth; z++)
    {
        for (unsigned int x = 0; x < gridSettings.width; x++)
        {
            unsigned int leftX = x;
            unsigned int rightX = x;
            unsigned int backZ = z;
            unsigned int frontZ = z;

            if (x > 0)
            {
                leftX = x - 1;
            }

            if (x + 1 < gridSettings.width)
            {
                rightX = x + 1;
            }

            if (z > 0)
            {
                backZ = z - 1;
            }

            if (z + 1 < gridSettings.depth)
            {
                frontZ = z + 1;
            }

            float leftHeight =
                heights[z * gridSettings.width + leftX];
            float rightHeight =
                heights[z * gridSettings.width + rightX];
            float backHeight =
                heights[backZ * gridSettings.width + x];
            float frontHeight =
                heights[frontZ * gridSettings.width + x];

            DirectX::SimpleMath::Vector3 normal(
                leftHeight - rightHeight,
                2.0f * gridSettings.cellSize,
                backHeight - frontHeight
            );
            normal.Normalize();

            unsigned int vertexIndex = z * gridSettings.width + x;
            vertices[vertexIndex].normal = normal;
        }
    }
}

const WaterVertex* WaterSurface::GetVertices() const
{
    return vertices.data();
}

unsigned int WaterSurface::GetVertexCount() const
{
    return static_cast<unsigned int>(vertices.size());
}

const unsigned int* WaterSurface::GetIndices() const
{
    return indices.data();
}

unsigned int WaterSurface::GetIndexCount() const
{
    return static_cast<unsigned int>(indices.size());
}

const WaterGridSettings& WaterSurface::GetGridSettings() const
{
    return gridSettings;
}

const DirectX::SimpleMath::Matrix& WaterSurface::GetWorld() const
{
    return world;
}
