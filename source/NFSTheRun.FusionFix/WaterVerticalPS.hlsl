Texture2D source : register(t0);

float4 main(float4 position : SV_Position) : SV_Target
{
    uint width, height;
    source.GetDimensions(width, height);
    int2 p = int2(position.xy);
    float3 sum = 0;
    [unroll]
    for (int i = -7; i <= 7; ++i)
    {
        float4 encoded = source.Load(int3(p.x, clamp(p.y + i, 0, int(height) - 1), 0));
        float3 color = encoded.rgb * encoded.a;

        // Roll off lamp cores before averaging, preserving the hue.
        float peak = max(color.r, max(color.g, color.b));
        float excess = max(0, peak - .012);
        color *= (.012 + excess / (1 + 50 * excess)) / max(.012, peak);
        sum += color * (8 - abs(i));
    }
    return float4(sum / 64, 1);
}
