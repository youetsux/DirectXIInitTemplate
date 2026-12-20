cbuffer SceneConstants : register(b0)
{
    row_major float4x4 viewProjection;
};

cbuffer WaterConstants : register(b1)
{
    row_major float4x4 world;
    float4 waterColor;
};

struct VertexInput
{
    float3 position : POSITION;
};

struct VertexOutput
{
    float4 position : SV_POSITION;
};

VertexOutput VSMain(VertexInput input)
{
    VertexOutput output;
    float4 worldPosition = mul(float4(input.position, 1.0f), world);
    output.position = mul(worldPosition, viewProjection);
    return output;
}
