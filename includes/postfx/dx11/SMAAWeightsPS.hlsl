#include "SMAACommon.hlsli"

Texture2D EdgesTex : register(t0);
Texture2D AreaTex : register(t1);
Texture2D SearchTex : register(t2);

float4 main(float4 position : SV_POSITION, float2 texcoord : TEXCOORD0, float2 pixcoord : TEXCOORD1, float4 offset[3] : TEXCOORD2) : SV_TARGET
{
    return SMAABlendingWeightCalculationPS(texcoord, pixcoord, offset, EdgesTex, AreaTex, SearchTex, 0.0);
}
