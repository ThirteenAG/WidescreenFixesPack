// Spreads the light away from the sun: every pixel gathers what lies between it and the sun. Alpha stays in place
sampler2D Light : register(s0);

float4 Ray : register(c0);      // xy: the sun on the picture, z: the part of the way to it a sample covers, w: decay

static const int Samples = 24;

float4 main(float2 uv : TEXCOORD0) : COLOR
{
    float2 step = (Ray.xy - uv) * Ray.z;
    float3 colour = 0.0f;
    float weight = 1.0f;
    float total = 0.0f;

    [unroll]
    for (int i = 0; i < Samples; i++)
    {
        colour += tex2Dlod(Light, float4(uv + step * i, 0.0f, 0.0f)).xyz * weight;
        total += weight;
        weight *= Ray.w;
    }
    return float4(colour / total, tex2Dlod(Light, float4(uv, 0.0f, 0.0f)).w);
}
