cbuffer WaterConstants : register(b1)
{
    float4 waterColor;
    row_major float4x4 world;
};

Texture2D waterTexture : register(t0);
SamplerState waterSampler : register(s0);

struct PixelInput
{
    float4 position : SV_POSITION;
    float3 normal : NORMAL;
    float2 textureCoordinate : TEXCOORD;
};

float4 PSMain(PixelInput input) : SV_TARGET
{
    float3 lightDirection = normalize(float3(0.3f, 1.0f, 0.4f));
    float diffuse = saturate(dot(normalize(input.normal), lightDirection));
    float brightness = 0.35f + diffuse * 0.65f;
    float4 textureColor = waterTexture.Sample(
        waterSampler,
        input.textureCoordinate
    );

    return float4(
        textureColor.rgb * waterColor.rgb * brightness,
        textureColor.a * waterColor.a
    );
}
