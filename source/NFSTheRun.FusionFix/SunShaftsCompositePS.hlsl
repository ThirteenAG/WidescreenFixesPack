// Added to the scene, before the game makes its bloom and the colours of the screen from it
#include "SunShaftsCommon.hlsli"

// Around the sun the light adds up to much more than far from it: past this it grows slower, so that what stands in
// front of the sun keeps its contrast
static const float Knee = 1.0f;

float4 main(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    float4 shafts = Source.SampleLevel(Linear, uv, 0.0f);
    float3 colour = shafts.xyz / (max(shafts.x, max(shafts.y, shafts.z)) + Knee);

    // A bright sky has the light of the sun already, and would only turn white
    return float4(colour * shafts.w * shafts.w * Strength * Disc, 0.0f);
}
