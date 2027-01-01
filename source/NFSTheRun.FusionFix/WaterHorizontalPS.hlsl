Texture2D source : register(t0);

float4 main(float4 position : SV_Position) : SV_Target
{
    uint width, height;
    source.GetDimensions(width, height);
    int2 p = int2(position.xy);
    float3 sum = 0;
    [unroll]
    for (int i = -2; i <= 2; ++i)
        sum += source.Load(int3(clamp(p.x + i, 0, int(width) - 1), p.y, 0)).rgb * (3 - abs(i));

    // A constant multiplier keeps bilinear interpolation linear for the original water shaders.
    return float4(sum / 9, 1);
}
