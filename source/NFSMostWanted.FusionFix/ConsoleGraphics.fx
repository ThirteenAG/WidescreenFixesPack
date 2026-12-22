// The Xbox 360 version's picture: the scene is drawn in high dynamic range, its exposure adapts to the average
// brightness, the bright sky blooms over what is in front of it, and the colour filter follows cubic curves.

texture SourceTex;      // the picture a pass reads
texture QuarterTex;     // the small scene, its luminance in alpha
texture BloomTex;
texture VignetteTex;    // UVESVIGNETTE
texture FocusTex;       // how far a pixel is out of focus
texture AdaptedTex;     // the adapted luminance, one pixel
float2 TexelSize;       // of the target for the box filter, of the source for the blurs
float2 AdaptSpeed;      // to a brighter scene, to a darker scene
float4 Coeffs[4];       // the colour curves: black curve in x, tinted colour curve in yzw
float Desaturation;
float VignetteStrength;
float Brightness;
float FocusBlur;

static const float3 LuminanceWeights = float3(0.2125, 0.7154, 0.0721);
static const float MiddleGray = 0.14;
static const float BloomScale = 4.0;

#define SAMPLER(name, tex, filter) sampler2D name = sampler_state { Texture = <tex>; MinFilter = filter; MagFilter = filter; MipFilter = None; AddressU = Clamp; AddressV = Clamp; SRGBTexture = false; }
SAMPLER(SourceSampler, SourceTex, Linear);
SAMPLER(QuarterSampler, QuarterTex, Linear);
SAMPLER(BloomSampler, BloomTex, Linear);
SAMPLER(VignetteSampler, VignetteTex, Linear);
SAMPLER(FocusSampler, FocusTex, Point);
SAMPLER(AdaptedSampler, AdaptedTex, Point);

void FullscreenVS(inout float4 position : POSITION, inout float2 uv : TEXCOORD0)
{
}

// 16 samples spread over the destination pixel (TexelSize = its size)
float4 Box(float2 uv)
{
    float4 sum = 0;
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 4; x++)
            sum += tex2Dlod(SourceSampler, float4(uv + (float2(x, y) - 1.5) * 0.25 * TexelSize, 0, 0));
    return sum / 16.0;
}

float4 QuarterPS(float2 uv : TEXCOORD0) : COLOR0
{
    float3 color = Box(uv).rgb;
    return saturate(float4(color, dot(color, LuminanceWeights)));
}

// What the scene leaves transparent blooms: the sky, and to a degree lights, smoke and highlights on glass
float4 BrightSourcePS(float2 uv : TEXCOORD0) : COLOR0
{
    float4 color = Box(uv);
    return float4(saturate(color.rgb) * (1 - saturate(color.a)), 1);
}

float4 LuminancePS(float2 uv : TEXCOORD0) : COLOR0
{
    return dot(saturate(Box(uv).rgb), LuminanceWeights);
}

float4 AveragePS(float2 uv : TEXCOORD0) : COLOR0
{
    return Box(uv);
}

float4 AdaptPS(float2 uv : TEXCOORD0) : COLOR0
{
    float measured = Box(uv).r;
    float adapted = tex2D(AdaptedSampler, float2(0.5, 0.5)).r;
    adapted += (measured - adapted) * (measured > adapted ? AdaptSpeed.x : AdaptSpeed.y);
    return max(adapted, 0.06);
}

float Exposure()
{
    return MiddleGray / (tex2Dlod(AdaptedSampler, float4(0.5, 0.5, 0, 0)).r + 0.001);
}

float4 BrightPassPS(float2 uv : TEXCOORD0) : COLOR0
{
    return float4(saturate(tex2D(SourceSampler, uv).rgb * Exposure() - 0.5), 1);
}

float4 BlurPS(float2 uv : TEXCOORD0) : COLOR0
{
    float4 sum = 0;
    float total = 0;
    for (int y = -2; y <= 2; y++)
    {
        for (int x = -2; x <= 2; x++)
        {
            float weight = abs(x) + abs(y) <= 2 ? exp(-0.5 * (x * x + y * y)) : 0;
            sum += tex2Dlod(SourceSampler, float4(uv + float2(x, y) * TexelSize, 0, 0)) * weight;
            total += weight;
        }
    }
    return sum / total;
}

float4 BloomPS(float2 uv : TEXCOORD0) : COLOR0
{
    float4 sum = 0;
    for (int i = -7; i <= 7; i++)
        sum += tex2Dlod(SourceSampler, float4(uv + i * TexelSize, 0, 0)) * (2.0 / 7.5198848 * exp(i * i / -18.0));
    return sum;
}

// The game expects an empty alpha: it masks the mirror with it
float4 FilterPS(float2 uv : TEXCOORD0) : COLOR0
{
    float3 color = max(tex2D(SourceSampler, uv).rgb, 0);
    float4 small = tex2D(QuarterSampler, uv);
    color = lerp(color, small.rgb, tex2D(FocusSampler, uv).r);
    float luminance = small.a;
    float4 vignette = tex2D(VignetteSampler, uv);
    float4 curve = ((Coeffs[3] * luminance + Coeffs[2]) * luminance + Coeffs[1]) * luminance + Coeffs[0];
    float3 result = lerp(dot(color, LuminanceWeights), color, Desaturation) * curve.x + color * curve.yzw;
    result += vignette.y * VignetteStrength;
    result *= Brightness * vignette.z * 2.0 * Exposure();
    return float4(result + tex2D(BloomSampler, uv).rgb * BloomScale, 0);
}

// The rear view mirror goes through the same curves, with a brightness of its own
float4 MirrorPS(float2 uv : TEXCOORD0) : COLOR0
{
    float3 color = tex2D(SourceSampler, uv).rgb * 0.5;
    float luminance = dot(color, LuminanceWeights);
    float4 curve = ((Coeffs[3] * luminance + Coeffs[2]) * luminance + Coeffs[1]) * luminance + Coeffs[0];
    return float4((lerp(luminance, color, Desaturation) * curve.x + color * curve.yzw) * 1.4, 1);
}

// Without the colour filter, only the exposure and the bloom
float4 PlainPS(float2 uv : TEXCOORD0) : COLOR0
{
    return float4(tex2D(SourceSampler, uv).rgb * 2.0 * Exposure() + tex2D(BloomSampler, uv).rgb * BloomScale, 0);
}

// The sky glows: its alpha is 0, wherever the depth is still clear
float4 SkyPS() : COLOR0
{
    return 0;
}

float4 FocusFarPS() : COLOR0
{
    return FocusBlur;
}

float4 FocusNearPS() : COLOR0
{
    return FocusBlur;
}

#define TECHNIQUE(name, mask, depth) DEPTHTECHNIQUE(name, mask, depth, LessEqual)
#define DEPTHTECHNIQUE(name, mask, depth, test) technique name { pass P0 { VertexShader = compile vs_3_0 FullscreenVS(); PixelShader = compile ps_3_0 name##PS(); \
    ZEnable = depth; ZFunc = test; ZWriteEnable = false; AlphaBlendEnable = false; AlphaTestEnable = false; StencilEnable = false; CullMode = None; \
    ScissorTestEnable = false; SRGBWriteEnable = false; FillMode = Solid; ColorWriteEnable = mask; } }

TECHNIQUE(Quarter, 15, false)
TECHNIQUE(BrightSource, 15, false)
TECHNIQUE(Luminance, 15, false)
TECHNIQUE(Average, 15, false)
TECHNIQUE(Adapt, 15, false)
TECHNIQUE(BrightPass, 15, false)
TECHNIQUE(Blur, 15, false)
TECHNIQUE(Bloom, 15, false)
TECHNIQUE(Filter, 15, false)
TECHNIQUE(Mirror, 7, false)
TECHNIQUE(Plain, 15, false)
TECHNIQUE(Sky, 8, true)
DEPTHTECHNIQUE(FocusFar, 15, true, LessEqual)
DEPTHTECHNIQUE(FocusNear, 15, true, GreaterEqual)
