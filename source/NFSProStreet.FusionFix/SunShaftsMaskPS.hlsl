// The light the shafts are made of: the bright sky around the sun, black wherever something stands in front of it.
// Alpha is how far the scene is from white
sampler2D Scene : register(s0);
sampler2D Depth : register(s1);

float4 Sun : register(c0);      // xyz: direction to the sun in view space, w: cosine of the angle where the light ends
float4 View : register(c1);     // xy: tangents of half the field of view, z: cosine of the angle of full light, w: aspect ratio
float4 Texel : register(c2);    // xy: half a texel of the scene

// The scene is stored as x / (1 + x)
static const float Brightest = 2.0f;

float Sky(float2 uv)
{
    return tex2Dlod(Depth, float4(uv, 0.0f, 0.0f)).x >= 1.0f ? 0.25f : 0.0f;
}

float4 main(float2 uv : TEXCOORD0) : COLOR
{
    float3 direction = normalize(float3((uv.x * 2.0f - 1.0f) * View.x, (1.0f - uv.y * 2.0f) * View.y, 1.0f));
    float light = smoothstep(Sun.w, View.z, dot(direction, Sun.xyz));

    // Four texels of the depth for each one here, or wires and branches would flicker
    light *= Sky(uv + Texel.xy * float2(-1.0f, -1.0f)) + Sky(uv + Texel.xy * float2(1.0f, -1.0f)) +
        Sky(uv + Texel.xy * float2(-1.0f, 1.0f)) + Sky(uv + Texel.xy * float2(1.0f, 1.0f));

    // Dark clouds in front of the sun let nothing through
    float3 colour = tex2D(Scene, uv).xyz;
    float room = 1.0f - dot(colour, float3(0.299f, 0.587f, 0.114f));
    colour /= max(1.0f - colour, 0.01f);
    float peak = max(colour.x, max(colour.y, colour.z));
    colour *= min(peak, Brightest) / max(peak, 0.001f);
    light *= smoothstep(0.4f, 1.0f, peak);

    // No jump when the sun leaves the picture
    float2 edge = min(uv, 1.0f - uv) * float2(View.w, 1.0f);
    light *= saturate(min(edge.x, edge.y) * 16.0f);

    return float4(colour * light, room);
}
