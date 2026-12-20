cbuffer SceneConstants : register(b0)
{
    row_major float4x4 viewProjection;
};

cbuffer WaterConstants : register(b1)
{
    float4 waterColor;
    row_major float4x4 world;
};

struct VertexInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float2 textureCoordinate : TEXCOORD;
};

struct VertexOutput
{
    float4 position : SV_POSITION;
    float3 normal : NORMAL;
    float2 textureCoordinate : TEXCOORD;
};

VertexOutput VSMain(VertexInput input)
{
    VertexOutput output;
    float4 worldPosition = mul(float4(input.position, 1.0f), world);
    output.position = mul(worldPosition, viewProjection);
    output.normal = normalize(mul(input.normal, (float3x3)world));
    output.textureCoordinate = input.textureCoordinate;
    return output;
}
