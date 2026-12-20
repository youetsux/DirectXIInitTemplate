#pragma once

class WaterSurface;

namespace WaterRenderer
{
    bool Initialize(const WaterSurface& waterSurface);
    void Release();

    void Draw(const WaterSurface& waterSurface);
}
