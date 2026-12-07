#include "SMAACommon.hlsli"

Texture2D ColorGammaTex : register(t0);

float4 main(float4 position : SV_POSITION, float2 texcoord : TEXCOORD0, float4 offset[3] : TEXCOORD1) : SV_TARGET
{
    return float4(SMAALumaEdgeDetectionPS(texcoord, offset, ColorGammaTex), 0.0, 0.0);
}
