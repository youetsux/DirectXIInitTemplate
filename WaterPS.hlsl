cbuffer WaterConstants : register(b1)
{
    row_major float4x4 world;
    float4 waterColor;
};

float4 PSMain() : SV_TARGET
{
    return waterColor;
}
