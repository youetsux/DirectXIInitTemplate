#include "pch.h"
#include "WaterSurface.h"

#include <cmath>

WaterSurface::WaterSurface(const WaterGridSettings& settings)
{
    gridSettings = settings;
    world = DirectX::SimpleMath::Matrix::Identity;
    totalTime = 0.0f;

    waveParameters =
    {
        {
            DirectX::SimpleMath::Vector2(1.0f, 0.2f),
            0.16f,
            4.5f,
            0.70f
        },
        {
            DirectX::SimpleMath::Vector2(-0.5f, 1.0f),
            0.10f,
            2.8f,
            0.50f
        },
        {
            DirectX::SimpleMath::Vector2(1.0f, -1.0f),
            0.055f,
            1.6f,
            0.35f
        },
        {
            DirectX::SimpleMath::Vector2(-1.0f, -0.5f),
            0.025f,
            0.9f,
            0.25f
        }
    };
    NormalizeWaveDirections();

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

    for (unsigned int z = 0; z < gridSettings.depth; z++)
    {
        for (unsigned int x = 0; x < gridSettings.width; x++)
        {
            unsigned int vertexIndex = z * gridSettings.width + x;
            WaterVertex& vertex = vertices[vertexIndex];

            float height = 0.0f;

            for (unsigned int waveIndex = 0;
                waveIndex < waveParameters.size();
                waveIndex++)
            {
                const WaveParameter& wave =
                    waveParameters[waveIndex];

                if (wave.wavelength <= 0.0f)
                {
                    continue;
                }

                float waveNumber =
                    DirectX::XM_2PI / wave.wavelength;
                float distance =
                    vertex.position.x * wave.direction.x +
                    vertex.position.z * wave.direction.y;
                float phase = waveNumber *
                    (distance + totalTime * wave.speed);

                height += std::sin(phase) * wave.amplitude;
            }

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

void WaterSurface::SetWaveParameters(
    const std::vector<WaveParameter>& newWaveParameters)
{
    waveParameters = newWaveParameters;
    NormalizeWaveDirections();
    Update(0.0f);
}

const std::vector<WaveParameter>& WaterSurface::GetWaveParameters() const
{
    return waveParameters;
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

void WaterSurface::NormalizeWaveDirections()
{
    for (unsigned int waveIndex = 0;
        waveIndex < waveParameters.size();
        waveIndex++)
    {
        WaveParameter& wave = waveParameters[waveIndex];
        float directionLength = std::sqrt(
            wave.direction.x * wave.direction.x +
            wave.direction.y * wave.direction.y
        );

        if (directionLength > 0.0f)
        {
            wave.direction.x /= directionLength;
            wave.direction.y /= directionLength;
        }
        else
        {
            wave.direction = DirectX::SimpleMath::Vector2::UnitX;
        }
    }
}
