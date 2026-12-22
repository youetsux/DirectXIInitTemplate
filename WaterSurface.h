#pragma once

#include <SimpleMath.h>
#include <vector>

struct WaterGridSettings
{
    // widthとdepthは、マスの数ではなく頂点の数を表す。
    unsigned int width;
    unsigned int depth;
    float cellSize;
    float centerZ = 0.0f; // 格子の中心のZ座標

    // 波による変位を加える前の格子点を返す。
    DirectX::SimpleMath::Vector3 GetPosition(unsigned int x, unsigned int z) const;
};

struct WaterVertex
{
    DirectX::SimpleMath::Vector3 position;
    DirectX::SimpleMath::Vector3 normal;
    DirectX::SimpleMath::Vector2 textureCoordinate;
};

struct WaveParameter
{
    DirectX::SimpleMath::Vector2 direction;
    float amplitude;
    float wavelength;
    float speed;
    float nearAmplitudeScale = 1.0f; // 手前の振幅倍率
    float farAmplitudeScale = 1.0f;  // 奥の振幅倍率
    float lodStart = 6.4f;           // 振幅を変え始める距離
    float lodEnd = 9.8f;             // 奥の倍率に達する距離
    float farFrequencyScaleZ = 1.0f; // 奥の端でのZ方向の空間周波数倍率
};

class WaterSurface
{
public:
    explicit WaterSurface(const WaterGridSettings& settings);

    bool IsValid() const;
    void SetWaveLod(const DirectX::SimpleMath::Vector3& cameraPosition, bool enabled);
    void SetDepthFrequencyEnabled(bool enabled);
    void Update(float elapsedTime);

    void SetWaveParameters(
        const std::vector<WaveParameter>& newWaveParameters);
    const std::vector<WaveParameter>& GetWaveParameters() const;

    const WaterVertex* GetVertices() const;
    unsigned int GetVertexCount() const;

    const unsigned int* GetIndices() const;
    unsigned int GetIndexCount() const;

    float GetTotalTime() const;
    const WaterGridSettings& GetGridSettings() const;
    const DirectX::SimpleMath::Matrix& GetWorld() const;

private:
    WaterGridSettings gridSettings;
    std::vector<WaterVertex> vertices;
    std::vector<unsigned int> indices;
    std::vector<WaveParameter> waveParameters;
    DirectX::SimpleMath::Matrix world;
    float totalTime;
    DirectX::SimpleMath::Vector3 lodCameraPosition = DirectX::SimpleMath::Vector3::Zero;
    bool waveLodEnabled = false;
    bool depthFrequencyEnabled = false;

    void NormalizeWaveDirections();
};
