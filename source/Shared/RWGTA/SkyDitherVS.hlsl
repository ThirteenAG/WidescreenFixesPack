float4x4 transform : register(c0);

void main(float4 position : POSITION, float4 colour : COLOR0, out float4 outPosition : POSITION, out float4 outColour : COLOR0)
{
    outPosition = mul(position, transform);
    outColour = colour;
}
