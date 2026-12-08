// A quad over the whole target
void main(float4 position : POSITION, float2 uv : TEXCOORD0, out float4 outPosition : POSITION, out float2 outUV : TEXCOORD0)
{
    outPosition = position;
    outUV = uv;
}
