#include "SMAACommon.hlsli"

void main(uint id : SV_VertexID, out float4 position : SV_POSITION, out float2 texcoord : TEXCOORD0, out float2 pixcoord : TEXCOORD1,
    out float4 offset[3] : TEXCOORD2)
{
    FullscreenTriangle(id, position, texcoord);
    SMAABlendingWeightCalculationVS(texcoord, pixcoord, offset);
}
