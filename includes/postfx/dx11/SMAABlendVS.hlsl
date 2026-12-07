#include "SMAACommon.hlsli"

void main(uint id : SV_VertexID, out float4 position : SV_POSITION, out float2 texcoord : TEXCOORD0, out float4 offset : TEXCOORD1)
{
    FullscreenTriangle(id, position, texcoord);
    SMAANeighborhoodBlendingVS(texcoord, offset);
}
