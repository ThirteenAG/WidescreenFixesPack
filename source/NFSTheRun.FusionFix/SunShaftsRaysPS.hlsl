// Spreads the light away from the sun: every pixel gathers what lies between it and the sun. Alpha stays in place
#include "SunShaftsCommon.hlsli"

static const int Samples = 24;

float4 main(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    float2 step = (SunPosition - uv) * RayStep;
    float3 colour = 0.0f;
    float weight = 1.0f;
    float total = 0.0f;

    [unroll]
    for (int i = 0; i < Samples; i++)
    {
        colour += Source.SampleLevel(Linear, uv + step * i, 0.0f).xyz * weight;
        total += weight;
        weight *= RayDecay;
    }
    return float4(colour / total, Source.SampleLevel(Linear, uv, 0.0f).w);
}
