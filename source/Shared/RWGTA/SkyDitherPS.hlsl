// Interleaved gradient noise: every 0..1 value once within a few pixels, without visible clumps
float Noise(float2 pixel)
{
    return frac(52.9829189 * frac(dot(pixel, float2(0.06711056, 0.00583715))));
}

float4 main(float4 colour : COLOR0, float2 pixel : VPOS) : COLOR
{
    // Rounding to the 8 bits of the frame now goes up or down by how close the colour is to either step, with its own
    // pattern per channel
    float3 noise = float3(Noise(pixel), Noise(pixel + float2(47.0, 17.0)), Noise(pixel + float2(113.0, 59.0)));
    return float4(colour.rgb + (noise - 0.5) / 255.0, 1.0);
}
