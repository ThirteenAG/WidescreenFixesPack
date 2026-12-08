// Blended over the scene with INVDESTCOLOR and ONE, which never goes past white
sampler2D Shafts : register(s0);

float4 Colour : register(c0);

// Around the sun the light adds up to much more than far from it: past this it grows slower, so that what stands in
// front of the sun keeps its contrast
static const float Knee = 0.35f;

float4 main(float2 uv : TEXCOORD0, float2 pixel : VPOS) : COLOR
{
    float4 shafts = tex2D(Shafts, uv);
    float3 colour = shafts.xyz;
    colour *= Colour.xyz / (max(colour.x, max(colour.y, colour.z)) + Knee);
    colour /= 1.0f + colour;

    // A bright sky has the light of the sun already, and would only turn white
    colour *= shafts.w * shafts.w;

    // The shafts are smoother than the steps of an 8 bit target
    float noise = frac(52.9829189f * frac(dot(pixel, float2(0.06711056f, 0.00583715f)))) - 0.5f;
    return float4(colour + noise / 255.0f * step(0.5f / 255.0f, colour), 0.0f);
}
