// The last pass of the engine's ambient occlusion: the vertical blur, multiplied onto the lit picture. Same as the
// engine's shader, but light that surfaces give off themselves (lamps, signs, lit windows) isn't darkened.

cbuffer Constants : register(b0)
{
    float2 inverseResolution;
    float blurRadius;
    float blurFalloff;
    float sharpness;
    float fogAmount;
    float fogFalloff;
    float powerExponent;
};

Texture2D<float4> occlusionTexture : register(t0);
Texture2D<float4> depthTexture : register(t1);
Texture2D<float4> albedoTexture : register(t2);    // square root
Texture2D<float4> lightTexture : register(t3);     // ambient light on the surface and its own light, the multiplier in alpha
SamplerState linearSampler : register(s0);

// Ambient light doesn't make a surface brighter than its colour times this. From twice that on, all of the light counts as
// the surface's own
static const float MaxAmbient = 1.0;
static const float MinAlbedo = 0.05;

float Max3(float3 v)
{
    return max(v.r, max(v.g, v.b));
}

// How much of the picture's light is the surface's own
float OwnLight(int2 texel)
{
    float4 light = lightTexture.Load(int3(texel, 0));
    float3 albedo = albedoTexture.Load(int3(texel, 0)).rgb;
    float ambient = max(Max3(albedo * albedo), MinAlbedo) * MaxAmbient;
    return saturate(2.0 - 2.0 * ambient / max(Max3(light.rgb) * light.a * 8.0, 0.0001));
}

float4 main(float4 position : SV_Position, float2 uv : TEXCOORD0) : SV_Target
{
    float depth = depthTexture.SampleLevel(linearSampler, uv, 0).x;
    float2 sum = float2(occlusionTexture.SampleLevel(linearSampler, uv, 0).x, 1.0);

    // Between two texels each
    for (float r = 1.5; r <= blurRadius; r += 2.0)
    {
        for (float side = -1.0; side <= 1.0; side += 2.0)
        {
            float difference = depthTexture.SampleLevel(linearSampler, uv + float2(0.0, (r - 0.5) * side * inverseResolution.y), 0).x - depth;
            float weight = exp(-r * r * blurFalloff - difference * difference * sharpness);
            sum += float2(occlusionTexture.SampleLevel(linearSampler, uv + float2(0.0, r * side * inverseResolution.y), 0).x, 1.0) * weight;
        }
    }

    float fog = lerp(1.0, exp(-depth * depth * fogFalloff), fogAmount);
    float occlusion = pow(saturate(1.0 - (1.0 - sum.x / sum.y) * fog), powerExponent);
    return float4(lerp(occlusion, 1.0, OwnLight(int2(position.xy))).xxx, 1.0);
}
