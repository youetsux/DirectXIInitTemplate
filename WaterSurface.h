#pragma once

#include <SimpleMath.h>
#include <vector>

struct WaterGridSettings
{
    // widthとdepthは、マスの数ではなく頂点の数を表す。
    unsigned int width;
    unsigned int depth;
    float cellSize;
};

struct WaterVertex
{
    DirectX::SimpleMath::Vector3 position;
    DirectX::SimpleMath::Vector3 normal;
    DirectX::SimpleMath::Vector2 textureCoordinate;
};

class WaterSurface
{
public:
    explicit WaterSurface(const WaterGridSettings& settings);

    bool IsValid() const;
    void Update(float elapsedTime);

    const WaterVertex* GetVertices() const;
    unsigned int GetVertexCount() const;

    const unsigned int* GetIndices() const;
    unsigned int GetIndexCount() const;

    const WaterGridSettings& GetGridSettings() const;
    const DirectX::SimpleMath::Matrix& GetWorld() const;

private:
    WaterGridSettings gridSettings;
    std::vector<WaterVertex> vertices;
    std::vector<unsigned int> indices;
    std::vector<float> heights;
    DirectX::SimpleMath::Matrix world;
    float totalTime;
};
