cbuffer SceneConstants : register(b0)
{
    row_major float4x4 viewProjection;
    float4 cameraPosition;
    float4 lightDirection;
    row_major float4x4 clipToWorldDirection;
    float4 skySettings; // haze enabled, half horizontal projection scale, image W/H, far edge slope
};

cbuffer WaterConstants : register(b1)
{
    float4 waterColor;
    row_major float4x4 world;
    uint showFresnel;
    float waveTime;
    float rippleStrength;
    uint useOceanColor;
    uint rippleTest;
};

Texture2D surfaceTexture : register(t0);
SamplerState surfaceSampler : register(s0);

// Signed height relative to the plane through the eye and the far water edge.
float EdgeHeight(float3 ray)
{
    float2 normal = normalize(float2(1.0f, -skySettings.w));
    return dot(ray.yz, normal);
}

float4 ApplyHaze(float4 color, float edgeHeight, bool skyPass)
{
    float fade = skyPass ? smoothstep(0.0f, 0.0125f, edgeHeight)
                         : smoothstep(0.00125f, 0.01125f, abs(edgeHeight));
    float maxHaze = skyPass ? 1.0f : 0.70f;
    float haze = skySettings.x * maxHaze * (1.0f - fade);
    float3 hazeColor = float3(182, 208, 229) / 255.0f;
    // The water blend state expects premultiplied alpha.
    return lerp(color, float4(hazeColor, 1.0f), haze);
}

float4 PSSky(float4 spriteColor : COLOR0, float2 uv : TEXCOORD0) : SV_TARGET
{
    float2 ndc = uv * float2(2, -2) + float2(-1, 1);
    float3 ray = mul(float4(ndc, 1, 1), clipToWorldDirection).xyz;
    float3 dir = normalize(ray);
    // Extend the cloud image slightly below the horizon.
    float height = EdgeHeight(dir);
    clip(height + 0.10f);
    float skyV = 1.0f - EdgeHeight(ray) * skySettings.y * skySettings.z;
    float4 sky = surfaceTexture.Sample(surfaceSampler, float2(uv.x, saturate(skyV)));
    return ApplyHaze(sky * spriteColor, height, true);
}

struct PixelInput
{
    float4 position : SV_POSITION;
    float3 worldPosition : TEXCOORD1;
    float3 normal : NORMAL;
    float2 textureCoordinate : TEXCOORD;
};

float4 PSSeabed(PixelInput input) : SV_TARGET
{
    return surfaceTexture.Sample(surfaceSampler, input.textureCoordinate);
}

struct Ripple
{
    float2 direction;
    float wavelength;
    float speed;
    float slope;    // 高さの振幅に波数を掛けた最大傾斜
    float phase;
};

// 風向きを中心に進行方向をずらし、波長ごとに速さと初期位相を変える。
static const int rippleCount = 10;
static const Ripple ripples[rippleCount] =
{
    // 方向 (X, Z)            波長    速さ    傾斜    位相
    { float2( 0.31f, 1.0f), 0.296f, 0.235f, 0.075f, 0.30f },
    { float2(-0.19f, 1.0f), 0.237f, 0.218f, 0.068f, 3.70f },
    { float2( 0.57f, 1.0f), 0.191f, 0.206f, 0.064f, 1.60f },
    { float2( 0.04f, 1.0f), 0.158f, 0.190f, 0.070f, 5.10f },
    { float2(-0.44f, 1.0f), 0.132f, 0.177f, 0.053f, 2.30f },
    { float2( 0.39f, 1.0f), 0.109f, 0.165f, 0.062f, 4.60f },
    { float2(-0.08f, 1.0f), 0.093f, 0.152f, 0.054f, 0.90f },
    { float2( 0.61f, 1.0f), 0.076f, 0.144f, 0.045f, 5.80f },
    { float2(-0.33f, 1.0f), 0.062f, 0.133f, 0.041f, 2.90f },
    { float2( 0.17f, 1.0f), 0.048f, 0.121f, 0.038f, 4.10f }
};

float2 GetRippleSlope(float2 position)
{
    bool filterRipples = rippleTest == 0 || rippleTest == 3;
    bool usePhase = rippleTest < 2;
    float2 slope = float2(0.0f, 0.0f);
    [unroll]
    for (int i = 0; i < rippleCount; ++i)
    {
        Ripple wave = ripples[i];
        float2 direction = normalize(wave.direction);
        float cycles = dot(position, direction) / wave.wavelength;

        // 画面上で1周期が数ピクセル以下になる波を弱め、ちらつきを抑える。
        //float weight = filterRipples
        //    ? 1.0f - smoothstep(0.18f, 0.48f, fwidth(cycles)) : 1.0f;
        float weight = 1.0f;
        float phase = usePhase ? 6.2831853f * (cycles - waveTime * wave.speed / wave.wavelength)
            + wave.phase : 0.0f;

        // 正弦波をXとZで微分した傾斜を合成する。
        slope += direction * wave.slope * cos(phase) * weight;
    }
    return slope;
}

float4 PSMain(PixelInput input) : SV_TARGET
{
    // 高さ場の法線は (-dh/dx, 1, -dh/dz) に比例する。
    float3 normal = input.normal;
    float2 rippleSlope = GetRippleSlope(input.worldPosition.xz);
    normal.xz -= normal.y * rippleSlope * rippleStrength;
    normal = normalize(normal);
    float3 toLight = normalize(lightDirection.xyz);
    float3 toCamera = normalize(cameraPosition.xyz - input.worldPosition);

    // Schlickの近似式。水面を正面から見ると約2%、浅い角度ほど強く反射する。
    float facing = saturate(dot(normal, toCamera));
    float fresnel = 0.05f + 0.98f * pow(1.0f - facing, 5.0f);

    // Fキーでフレネル係数だけを白黒表示する。
    if (showFresnel != 0)
    {
        return float4(fresnel, fresnel, fresnel, 1.0f);
    }

    float diffuse = saturate(dot(normal, toLight));
    float brightness = 0.35f + diffuse * 0.65f;

    // Blinn-Phong法では光源方向と視線方向の中間ベクトルを使う。
    const float specularPower = 96.0f;
    const float specularStrength = 0.8f;
    float specular = 0.0f;
    if (diffuse > 0.0f && dot(normal, toCamera) > 0.0f)
    {
        float3 halfVector = normalize(toLight + toCamera);
        specular = pow(saturate(dot(normal, halfVector)), specularPower)
            * specularStrength;
    }

    // カメラから水面へ向かう視線を、波の法線で反射させる。
    float3 reflectionDirection = reflect(-toCamera, normal);

    // 水平線付近は白く、上空ほど青くなる空を簡易的に映す。（あんまり効果でない）
    float3 horizonColor = float3(0.90f, 0.95f, 1.00f);
    float3 zenithColor = float3(0.08f, 0.38f, 0.86f);
    float skyHeight = sqrt(saturate(reflectionDirection.y));
    float3 reflectionColor = lerp(horizonColor, zenithColor, skyHeight);

    float3 tint = waterColor.rgb;
    if (useOceanColor != 0)
    {
        // 谷は濃い青、光の通る波頭は青緑に寄せる。
        float crest = smoothstep(-0.18f, 0.45f, input.worldPosition.y);
        tint = lerp(tint, float3(0.035f, 0.46f, 0.50f), crest);
    }
    float3 water = tint * brightness * waterColor.a;
    float3 color = lerp(water, reflectionColor, fresnel) + specular;
    float opacity = lerp(waterColor.a, 1.0f, fresnel);
    return ApplyHaze(float4(color, opacity), EdgeHeight(-toCamera), false);
}
