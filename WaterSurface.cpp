#include "pch.h"
#include "WaterSurface.h"

#include <cmath>

DirectX::SimpleMath::Vector3 WaterGridSettings::GetPosition(
    unsigned int x, unsigned int z) const
{
    return DirectX::SimpleMath::Vector3(
        (static_cast<float>(x) - 0.5f * (width - 1)) * cellSize,
        0.0f,
        (static_cast<float>(z) - 0.5f * (depth - 1)) * cellSize
    );
}

WaterSurface::WaterSurface(const WaterGridSettings& settings)
{
    gridSettings = settings;
    world = DirectX::SimpleMath::Matrix::Identity;
    totalTime = 0.0f;

    const float amplitudeScale = 1.55f;
    waveParameters =
    {
        {
            DirectX::SimpleMath::Vector2(1.0f, 0.2f),
            0.16f * amplitudeScale,
            4.5f,
            0.70f
        },
        {
            DirectX::SimpleMath::Vector2(-0.5f, 1.0f),
            0.10f * amplitudeScale,
            2.8f,
            0.50f
        },
        {
            DirectX::SimpleMath::Vector2(1.0f, -1.0f),
            0.055f * amplitudeScale,
            1.6f,
            0.35f
        },
        {
            DirectX::SimpleMath::Vector2(-1.0f, -0.5f),
            0.025f * amplitudeScale,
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
    indices.reserve(indexCount);

    float textureRepeat = 8.0f;

    for (unsigned int z = 0; z < settings.depth; z++)
    {
        for (unsigned int x = 0; x < settings.width; x++)
        {
            unsigned int vertexIndex = z * settings.width + x;
            WaterVertex& vertex = vertices[vertexIndex];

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

    using DirectX::SimpleMath::Vector3;

    // Gerstner波の水平変位の倍率。0なら上下移動だけになる。
    const float steepness = 1.0f;

    for (unsigned int z = 0; z < gridSettings.depth; z++)
    {
        for (unsigned int x = 0; x < gridSettings.width; x++)
        {
            // 前フレームの変位が累積しないよう、必ず元の格子点から計算する。
            const Vector3 basePosition = gridSettings.GetPosition(x, z);
            Vector3 position = basePosition;
            Vector3 tangentX = Vector3::UnitX;
            Vector3 tangentZ = Vector3::UnitZ;

            for (const WaveParameter& wave : waveParameters)
            {
                if (wave.wavelength <= 0.0f)
                {
                    continue;
                }

                const float dx = wave.direction.x;
                const float dz = wave.direction.y;
                const float waveNumber = DirectX::XM_2PI / wave.wavelength;
                const float distance = basePosition.x * dx + basePosition.z * dz;
                const float phase = waveNumber * (distance + totalTime * wave.speed);
                const float sine = std::sin(phase);
                const float cosine = std::cos(phase);
                const float horizontal = steepness * wave.amplitude;

                // 山では頂点が集まり、谷では広がるように水平にも動かす。
                position.x += horizontal * dx * cosine;
                position.y += wave.amplitude * sine;
                position.z += horizontal * dz * cosine;

                // 変位を位相で微分し、X方向とZ方向の接線に加える。
                const Vector3 derivative(
                    -horizontal * dx * sine,
                    wave.amplitude * cosine,
                    -horizontal * dz * sine
                );
                tangentX += derivative * (dx * waveNumber);
                tangentZ += derivative * (dz * waveNumber);
            }

            WaterVertex& vertex = vertices[z * gridSettings.width + x];
            vertex.position = position;
            vertex.normal = tangentZ.Cross(tangentX);
            vertex.normal.Normalize();
        }
    }
}
void WaterSurface::SetWaveParameters(
    const std::vector<WaveParameter>& newWaveParameters)
{
    const float amplitudeScale = 1.55f;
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

float WaterSurface::GetTotalTime() const
{
    return totalTime;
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
