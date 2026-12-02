// The speed blur's last pass with the Xbox 360's mask: the blurred picture is blended over the screen by the blur's
// strength times the red channel of the UVESVIGNETTE texture (white at the screen's edges, black in the centre).

texture BlurTex;
texture MaskTex;
float BlurStrength;

sampler2D BlurSampler = sampler_state
{
    Texture = <BlurTex>;
    MinFilter = Linear;
    MagFilter = Linear;
    MipFilter = None;
    AddressU = Clamp;
    AddressV = Clamp;
    SRGBTexture = false;
};

sampler2D MaskSampler = sampler_state
{
    Texture = <MaskTex>;
    MinFilter = Linear;
    MagFilter = Linear;
    MipFilter = Linear;
    AddressU = Clamp;
    AddressV = Clamp;
    SRGBTexture = false;
};

float4 MaskedBlurPS(in float2 uv : TEXCOORD0) : COLOR0
{
    float3 blurred = tex2D(BlurSampler, uv).rgb;
    return float4(blurred, BlurStrength * tex2D(MaskSampler, uv).r);
}

technique MaskedBlur
{
    pass P0
    {
        VertexShader = null;
        PixelShader = compile ps_2_0 MaskedBlurPS();
        ZEnable = false;
        ZWriteEnable = false;
        AlphaBlendEnable = true;
        SrcBlend = SrcAlpha;
        DestBlend = InvSrcAlpha;
        BlendOp = Add;
        SeparateAlphaBlendEnable = false;
        AlphaTestEnable = false;
        StencilEnable = false;
        CullMode = None;
        FogEnable = false;
        ScissorTestEnable = false;
        ColorWriteEnable = Red | Green | Blue;
    }
}
