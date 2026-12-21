#pragma once

#include <SimpleMath.h>
#include <vector>

struct WaterGridSettings
{
    // widthとdepthは、マスの数ではなく頂点の数を表す。
    unsigned int width;
    unsigned int depth;
    float cellSize;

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
};

class WaterSurface
{
public:
    explicit WaterSurface(const WaterGridSettings& settings);

    bool IsValid() const;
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

    void NormalizeWaveDirections();
};
