// The light the shafts are made of: the bright sky around the sun, black wherever something stands in front of it.
// Alpha is how dark the scene is
#include "SunShaftsCommon.hlsli"

// Parts of the sun's own brightness
static const float Brightest = 0.06f;
static const float Cloud = 0.01f;

float Sky(float2 uv)
{
    return Depth.SampleLevel(Point, uv, 0.0f).x >= 1.0f ? 0.25f : 0.0f;
}

float4 main(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    float3 direction = normalize(float3((uv.x * 2.0f - 1.0f) * Tangents.x, (1.0f - uv.y * 2.0f) * Tangents.y, 1.0f));
    float light = smoothstep(OuterAngle, InnerAngle, dot(direction, Sun));

    // Four texels of the depth for each one here, or wires and branches would flicker
    light *= Sky(uv + HalfTexel * float2(-1.0f, -1.0f)) + Sky(uv + HalfTexel * float2(1.0f, -1.0f)) +
        Sky(uv + HalfTexel * float2(-1.0f, 1.0f)) + Sky(uv + HalfTexel * float2(1.0f, 1.0f));

    float3 colour = Source.SampleLevel(Linear, uv, 0.0f).xyz / Disc;
    float brightness = dot(colour, float3(0.299f, 0.587f, 0.114f)) / Brightest;

    // Dark clouds in front of the sun let nothing through
    float peak = max(colour.x, max(colour.y, colour.z));
    light *= smoothstep(Cloud, 3.0f * Cloud, peak);
    colour *= min(peak, Brightest) / (max(peak, 0.0001f) * Brightest);

    // No jump when the sun leaves the picture
    float2 edge = min(uv, 1.0f - uv) * float2(AspectRatio, 1.0f);
    light *= saturate(min(edge.x, edge.y) * 16.0f);

    return float4(colour * light, 1.0f / (1.0f + brightness));
}
