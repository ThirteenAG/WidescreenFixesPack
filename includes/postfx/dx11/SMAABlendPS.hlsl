#include "SMAACommon.hlsli"

Texture2D ColorTex : register(t0); // an sRGB view: the colours blend in linear light
Texture2D WeightsTex : register(t1);

float4 main(float4 position : SV_POSITION, float2 texcoord : TEXCOORD0, float4 offset : TEXCOORD1) : SV_TARGET
{
    float4 color = SMAANeighborhoodBlendingPS(texcoord, offset, ColorTex, WeightsTex);
    // The target isn't an sRGB view
    color.rgb = color.rgb <= 0.0031308 ? color.rgb * 12.92 : 1.055 * pow(abs(color.rgb), 1.0 / 2.4) - 0.055;
    return color;
}
