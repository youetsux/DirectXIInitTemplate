#pragma once

#include <SimpleMath.h>

class WaterSurface;

namespace WaterRenderer
{
    bool Initialize(const WaterSurface& waterSurface);
    void Release();

    void Draw(
        const WaterSurface& waterSurface,
        const DirectX::SimpleMath::Vector3& cameraPosition,
        bool showFresnel,
        bool showRipples,
        unsigned int rippleTest,
        bool showBackground,
        bool showHaze,
        bool useOceanColor);
}
