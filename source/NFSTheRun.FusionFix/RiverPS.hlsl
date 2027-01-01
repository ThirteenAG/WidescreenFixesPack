cbuffer Lighting : register(b0)
{
    float4 irradiance[4];
};

cbuffer View : register(b2)
{
    float4 time;
    float4 size;
};

Texture2D baseTex : register(t1);
Texture2D waves : register(t3);
Texture2D detail : register(t4);
Texture2D mirror : register(t12);
SamplerState wrapUV : register(s0);
SamplerState edge : register(s1);

float3 Ripple(Texture2D tex, float2 uv)
{
    float3 packed = tex.Sample(wrapUV, uv).rag * 2 - 1;
    float2 xy = float2(packed.x * packed.y, packed.z);
    return float3(xy, sqrt(saturate(1 - dot(xy, xy))));
}

// The water view is already filtered in linear light.
float3 Reflection(float2 uv, float2 slope, float distance)
{
    float range = saturate((distance - 10) / 140);
    float2 offset = slope * lerp(float2(.035, .045), float2(.092, .115), range);
    float4 color = mirror.SampleLevel(edge, saturate(uv + offset), 0);
    return color.rgb * color.a * 12;
}

void main(float4 screen : SV_Position, float4 tx : TEXCOORD0, float4 ty : TEXCOORD1,
    float4 tz : TEXCOORD2, float4 u : TEXCOORD3, out float4 normal : SV_Target0,
    out float4 diffuse : SV_Target1, out float4 mask : SV_Target2, out float4 light : SV_Target3)
{
    // Keep the river's normal, reflectance and lighting outputs for the deferred lights.
    float4 scroll = time.x * float4(1, 0, 1, 0);
    float4 st = (u.xyxy - scroll * float4(.054, 0, .09, 0)) * float4(.756, 1.512, 1, 2);
    float3 a = normalize(Ripple(waves, st.xy) + Ripple(waves, st.zw));
    st = (u.xyxy + scroll * float4(.008, 0, -.04, 0)) * float4(7.642, 7.642, 10, 10);
    float3 b = normalize(Ripple(detail, st.xy) + Ripple(detail, st.zw));
    float3 n = a * 1.2 + b * .5 + float3(0, 0, 1);
    float4 world = float4(normalize(float3(dot(tx.xyz, n), dot(ty.xyz, n), dot(tz.xyz, n))), 1);
    normal = float4(world.xyz * .5 + .5, .95);

    st = (u.xyxy - scroll * float4(.0261, 0, .0435, 0)) * float4(2.52, 5.04, 3.33333, 6.66667);
    float ripple = baseTex.Sample(wrapUV, st.zw).x - baseTex.Sample(wrapUV, st.xy).x;
    float3 albedo = max(0, float3(.002, .005, .01) + .082 * ripple);
    diffuse = float4(sqrt(albedo), .469042);
    mask = float4(dot(world, irradiance[3]), 0, 0, 0);
    float3 ambient = max(0, float3(dot(world, irradiance[0]), dot(world, irradiance[1]), dot(world, irradiance[2])));

    float2 slope = a.xy + b.xy * .65 + ripple * float2(.12, .08);
    float3 reflected = Reflection(screen.xy * size.zw, slope, rcp(max(screen.w, .0001)));
    float3 rgb = (albedo * ambient + reflected * smoothstep(.86, .99, abs(ty.z))) * .125;
    float m = ceil(saturate(max(max(rgb.x, rgb.y), max(rgb.z, .000001))) * 255) / 255;
    light = float4(rgb / m, m);
}
