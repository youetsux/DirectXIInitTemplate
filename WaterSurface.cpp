#include "pch.h"
#include "WaterSurface.h"

#include <algorithm>
#include <cmath>

DirectX::SimpleMath::Vector3 WaterGridSettings::GetPosition(
    unsigned int x, unsigned int z) const
{
    return DirectX::SimpleMath::Vector3(
        (static_cast<float>(x) - 0.5f * (width - 1)) * cellSize,
        0.0f,
        (static_cast<float>(z) - 0.5f * (depth - 1)) * cellSize + centerZ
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
        // 方向、振幅、波長、速さ、手前と奥の倍率、減衰の開始距離と終了距離、奥の周波数倍率
        {
            DirectX::SimpleMath::Vector2(1.0f, 0.2f),
            0.16f * amplitudeScale,
            4.5f,
            0.70f,
            1.30f,
            0.15f,
            5.0f, 24.0f, 3.0f
        },
        {
            DirectX::SimpleMath::Vector2(-0.5f, 1.0f),
            0.10f * amplitudeScale,
            2.8f,
            0.50f,
            1.15f,
            0.25f,
            6.0f, 26.0f, 1.5f
        },
        {
            DirectX::SimpleMath::Vector2(1.0f, -1.0f),
            0.055f * amplitudeScale,
            1.6f,
            0.35f,
            1.00f,
            0.40f,
            7.0f, 28.0f, 1.5f
        },
        {
            DirectX::SimpleMath::Vector2(-1.0f, -0.5f),
            0.025f * amplitudeScale,
            0.9f,
            0.25f,
            1.00f,
            0.60f,
            8.0f, 30.0f, 2.5f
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

    // 元の幅7.75で8回繰り返す大きさを保ち、格子を広げた分だけタイルを増やす。
    const float textureWorldSize = 7.75f / 8.0f;
    const float uvStep = settings.cellSize / textureWorldSize;

    for (unsigned int z = 0; z < settings.depth; z++)
    {
        for (unsigned int x = 0; x < settings.width; x++)
        {
            unsigned int vertexIndex = z * settings.width + x;
            WaterVertex& vertex = vertices[vertexIndex];

            vertex.textureCoordinate = DirectX::SimpleMath::Vector2(
                x * uvStep, z * uvStep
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

void WaterSurface::SetWaveLod(
    const DirectX::SimpleMath::Vector3& cameraPosition, bool enabled)
{
    lodCameraPosition = cameraPosition;
    waveLodEnabled = enabled;
}

void WaterSurface::SetDepthFrequencyEnabled(bool enabled)
{
    depthFrequencyEnabled = enabled;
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
    const float farDepth = -gridSettings.GetPosition(0, 0).z;

    for (unsigned int z = 0; z < gridSettings.depth; z++)
    {
        // 注視点から奥（-Z）の行だけ波の間隔を詰める。格子自体は動かさない。
        const float baseZ = gridSettings.GetPosition(0, z).z;
        float depthRatio = 0.0f;
        if (depthFrequencyEnabled && baseZ < 0.0f && farDepth > 0.0f)
        {
            depthRatio = -baseZ / farDepth;
        }

        for (unsigned int x = 0; x < gridSettings.width; x++)
        {
            // 前フレームの変位が累積しないよう、必ず元の格子点から計算する。
            const Vector3 basePosition = gridSettings.GetPosition(x, z);
            Vector3 position = basePosition;
            Vector3 tangentX = Vector3::UnitX;
            Vector3 tangentZ = Vector3::UnitZ;

            // 変形前の格子点から測った距離とその勾配は、全ての波で共通。
            float cameraDistance = 0.0f;
            Vector3 distanceGradient = Vector3::Zero;
            if (waveLodEnabled)
            {
                const Vector3 offset = basePosition - lodCameraPosition;
                cameraDistance = offset.Length();
                if (cameraDistance > 0.0f)
                {
                    distanceGradient = offset / cameraDistance;
                }
            }

            for (const WaveParameter& wave : waveParameters)
            {
                if (wave.wavelength <= 0.0f)
                {
                    continue;
                }

                const float dx = wave.direction.x;
                const float dz = wave.direction.y;
                const float waveNumber = DirectX::XM_2PI / wave.wavelength;

                // 周波数を直線的に増やす。位相にはそこまでの平均倍率を使う。
                const float increase = (wave.farFrequencyScaleZ - 1.0f) * depthRatio;
                const float waveZ = baseZ * (1.0f + 0.5f * increase);
                const float distance = basePosition.x * dx + waveZ * dz;
                const float phase = waveNumber * (distance + totalTime * wave.speed);
                const float sine = std::sin(phase);
                const float cosine = std::cos(phase);
                const float horizontal = steepness * wave.amplitude;

                // 大波から順に弱めるため、補間区間は波ごとに変える。
                float scale = 1.0f;
                float scaleSlope = 0.0f;
                const float range = wave.lodEnd - wave.lodStart;
                if (waveLodEnabled && range > 0.0f)
                {
                    const float t = std::clamp(
                        (cameraDistance - wave.lodStart) / range, 0.0f, 1.0f);
                    const float change = wave.farAmplitudeScale - wave.nearAmplitudeScale;
                    scale = wave.nearAmplitudeScale + change * t;

                    // 線形補間なので、区間内では倍率の傾きが一定、区間外ではゼロ。
                    if (t > 0.0f && t < 1.0f)
                    {
                        scaleSlope = change / range;
                    }
                }

                const Vector3 displacement(
                    horizontal * dx * cosine,
                    wave.amplitude * sine,
                    horizontal * dz * cosine
                );
                position += displacement * scale;

                // 変位を位相で微分し、X方向とZ方向の接線に加える。
                const Vector3 derivative(
                    -horizontal * dx * sine,
                    wave.amplitude * cosine,
                    -horizontal * dz * sine
                );
                tangentX += derivative * (dx * waveNumber * scale);
                // waveZを元のZで微分すると、その場所での周波数倍率になる。
                const float frequencyScaleZ = 1.0f + increase;
                tangentZ += derivative * (dz * waveNumber * scale * frequencyScaleZ);

                // 変位と倍率の積を微分するため、倍率の変化分も加える。
                tangentX += displacement * (scaleSlope * distanceGradient.x);
                tangentZ += displacement * (scaleSlope * distanceGradient.z);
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
