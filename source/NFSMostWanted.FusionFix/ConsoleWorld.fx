// The Xbox 360 version's materials: the world, its windows and trees, and the cars.
// Compiled with fxc /T fx_2_0; the plugin takes the shaders out of the techniques and draws the game's own passes
// with them, so the constants are in the registers of the game's shaders.

// The game's constants, by the order in its vertex shaders
float4x4 WorldTransform : register(vs, c0);
float4 WorldRest[15] : register(vs, c4);
float4x4 ShadowedTransform : register(vs, c4);
float4 ShadowedRest[11] : register(vs, c8);
float4x4 ShadowFirst : register(vs, c0);
float4x4 ShadowSecond : register(vs, c4);

float4x4 CarShadow : register(vs, c4);
float4 CarWorldView[3] : register(vs, c8);
float4 CarColours[3] : register(vs, c11);
float4 CarDirections[3] : register(vs, c14);
float4 CarRest[9] : register(vs, c17);

float4 PlainCarWorldView[3] : register(vs, c4);
float4 PlainCarColours[3] : register(vs, c7);
float4 PlainCarDirections[3] : register(vs, c10);
float4 PlainCarRest[9] : register(vs, c13);

// Set by the plugin
float4 SunColour : register(vs, c40);
float4 CarMaterial : register(vs, c41);         // x: size of the metallic flakes, y: range of the paint's opacity

float4 DiffuseColour : register(ps, c0);
float4 SpecularColour : register(ps, c1);
float SpecularPower : register(ps, c2);
float4 ShadowFilter : register(ps, c20);        // xy: distance of the samples, z: 1 when the map compares by itself, w: light in the shadows
float4 ShadowColour : register(ps, c21);
float4 CarSpecular : register(ps, c22);         // x: power, y: strength of the hot spot, z: 1 when the reflection holds what glows

sampler2D Sampler0 : register(s0);
sampler2D Sampler1 : register(s1);
sampler2D Sampler2 : register(s2);
sampler2D Sampler3 : register(s3);
sampler2D Sampler4 : register(s4);
samplerCUBE Cube0 : register(s0);
samplerCUBE Cube1 : register(s1);
sampler3D Flakes : register(s5);

static const float Brightness = 2.0;
static const float FogDistance = 7000.0;

struct Fog
{
    float3 Inscatter;
    float3 Extinction;
};

// The light that the air takes away and adds up to a depth. constants: (Br + Bm), 1 / (Br + Bm), Br, Bm,
// (1 - g)^2, 1 + g^2, -2g and the intensity
Fog GetFog(float depth, float3 view, float3 light, float4 total, float4 inverse, float4 rayleigh, float4 mie, float4 phase)
{
    Fog fog;
    const float cosine = dot(light, view);
    const float3 extinction = exp(-total.xyz * clamp(depth, 0.0, FogDistance));
    const float base = 1.0 / sqrt(phase.y + phase.z * cosine);
    const float3 colour = rayleigh.xyz * (1.0 + cosine * cosine) + mie.xyz * (phase.x * base * base * base);
    fog.Inscatter = saturate(colour * inverse.xyz * phase.w * (1.0 - extinction));
    fog.Extinction = saturate(extinction);
    return fog;
}

float Compare(sampler2D map, float3 position, float2 offset)
{
    const float2 place = position.xy + offset * ShadowFilter.xy;
    const float stored = tex2Dlod(map, float4(place, position.z, 0.0)).x;
    return ShadowFilter.z != 0.0 ? stored : step(position.z, stored);
}

// The share of the sun's light: nine samples; the shadows fade out at the far end of the map
float GetShadow(sampler2D map, float4 shadow)
{
    const float3 position = shadow.xyz / shadow.w;
    float sum = 0.0;
    for (int y = -1; y <= 1; y++)
    {
        for (int x = -1; x <= 1; x++)
            sum += Compare(map, position, float2(x, y));
    }
    return saturate(sum / 9.0 + ShadowFilter.w + saturate(1.0 - 4.0 * position.y));
}

float3 Decode(float3 normal)
{
    return normalize(normal * 2.0 - 1.0);
}

// ---------------------------------------------------------------------------------------------------- the world

struct WorldInput
{
    float4 Position : POSITION;
    float3 Normal : NORMAL;
    float4 Colour : COLOR0;
    float2 TexCoord : TEXCOORD0;
};

struct WorldOutput
{
    float4 Position : POSITION;
    float2 TexCoord : TEXCOORD0;
    float4 Shadow : TEXCOORD1;
    float4 Ambient : TEXCOORD2;
    float3 Diffuse : TEXCOORD3;
    float3 Inscatter : TEXCOORD4;
    float3 Extinction : TEXCOORD5;
};

// rest: the diffuse and ambient colours, the light, the texture offset, five fog constants, the fog scale, the eye
WorldOutput WorldVertex(WorldInput input, float4 position, float4 rest[11])
{
    WorldOutput output;
    output.Position = position;
    output.TexCoord = input.TexCoord + rest[3].xy;
    output.Shadow = 0.0;
    const float3 light = normalize(rest[2].xyz);
    const Fog fog = GetFog(position.w * rest[9].x, normalize(rest[10].xyz - input.Position.xyz), light, rest[4], rest[5], rest[6], rest[7], rest[8]);
    output.Ambient = float4(rest[1].rgb * rest[1].a, 1.0) * input.Colour;
    output.Diffuse = saturate(dot(input.Normal, light)) * SunColour.rgb;
    output.Inscatter = fog.Inscatter;
    output.Extinction = fog.Extinction;
    return output;
}

WorldOutput WorldShadowedVS(WorldInput input)
{
    WorldOutput output = WorldVertex(input, mul(input.Position, ShadowSecond), ShadowedRest);
    output.Shadow = mul(input.Position, ShadowFirst);
    return output;
}

WorldOutput WorldPlainVS(WorldInput input)
{
    float4 rest[11];
    for (int i = 0; i < 11; i++)
        rest[i] = WorldRest[i];
    return WorldVertex(input, mul(input.Position, WorldTransform), rest);
}

float4 WorldPS(WorldOutput input, uniform bool shadowed) : COLOR
{
    const float4 diffuse = tex2D(Sampler0, input.TexCoord);
    const float shadow = shadowed ? GetShadow(Sampler1, input.Shadow) : 1.0;
    const float3 colour = (input.Diffuse * shadow + input.Ambient.rgb) * diffuse.rgb * Brightness;
    return float4(colour * input.Extinction + input.Inscatter, diffuse.a * input.Ambient.a);
}

// The trees have no shadows on them
float4 TreePS(WorldOutput input) : COLOR
{
    const float4 diffuse = tex2D(Sampler0, input.TexCoord);
    return float4((input.Diffuse + input.Ambient.rgb) * diffuse.rgb * Brightness * input.Extinction + input.Inscatter, diffuse.a);
}

// rest: the diffuse and ambient colours, the light, five fog constants, the fog scale, the eye
WorldOutput TreeVS(WorldInput input)
{
    float4 rest[11] = { WorldRest[0], WorldRest[1], WorldRest[2], (float4)0.0, WorldRest[3], WorldRest[4], WorldRest[5], WorldRest[6], WorldRest[7], WorldRest[8], WorldRest[9] };
    return WorldVertex(input, mul(input.Position, WorldTransform), rest);
}

// ---------------------------------------------------------------------------------------------------- windows

struct WindowOutput
{
    WorldOutput World;
    float2 Reflection : TEXCOORD6;
    float2 Shine : TEXCOORD7;           // the highlight of the sun, the strength of the reflection
};

// rest: as for the trees, then the row of the view matrix that moves the reflection
WindowOutput WindowVertex(WorldInput input, float4 position, float4 rest[11])
{
    const float4 world[11] = { rest[0], rest[1], rest[2], (float4)0.0, rest[3], rest[4], rest[5], rest[6], rest[7], rest[8], rest[9] };
    WindowOutput output;
    output.World = WorldVertex(input, position, world);
    const float3 light = normalize(rest[2].xyz);
    const float3 view = normalize(rest[9].xyz - input.Position.xyz);
    output.Reflection = float2(input.TexCoord.x + dot(input.Normal, rest[10].xyz), input.TexCoord.y) * 0.5;
    output.Shine.x = pow(saturate(dot(2.0 * dot(input.Normal, light) * input.Normal - light, view)), 100.0);
    output.Shine.y = saturate(0.2 + 0.4 * (1.0 - dot(view, input.Normal)));
    return output;
}

WindowOutput WindowShadowedVS(WorldInput input)
{
    WindowOutput output = WindowVertex(input, mul(input.Position, ShadowSecond), ShadowedRest);
    output.World.Shadow = mul(input.Position, ShadowFirst);
    return output;
}

WindowOutput WindowPlainVS(WorldInput input)
{
    float4 rest[11];
    for (int i = 0; i < 11; i++)
        rest[i] = WorldRest[i];
    return WindowVertex(input, mul(input.Position, WorldTransform), rest);
}

float4 WindowColour(WindowOutput input, float3 reflection, float shadow)
{
    const float4 diffuse = tex2D(Sampler0, input.World.TexCoord);
    const float highlight = shadow * input.Shine.x * diffuse.a;
    const float3 colour = (input.World.Diffuse * shadow + input.World.Ambient.rgb) * diffuse.rgb + 2.0 * highlight + reflection * diffuse.a * input.Shine.y;
    return float4(colour * Brightness * input.World.Extinction + input.World.Inscatter, 1.0 - diffuse.a * input.Shine.x);
}

float4 WindowShadowedPS(WindowOutput input) : COLOR
{
    return WindowColour(input, tex2D(Sampler2, input.Reflection).rgb, GetShadow(Sampler1, input.World.Shadow));
}

float4 WindowPlainPS(WindowOutput input) : COLOR
{
    return WindowColour(input, tex2D(Sampler1, input.Reflection).rgb, 1.0);
}

// ---------------------------------------------------------------------------------------------------- with a normal map

struct BumpInput
{
    float4 Position : POSITION;
    float3 Normal : NORMAL;
    float4 Colour : COLOR0;
    float2 TexCoord : TEXCOORD0;
    float4 Tangent : TANGENT;
};

struct BumpOutput
{
    float4 Position : POSITION;
    float2 TexCoord : TEXCOORD0;
    float4 Shadow : TEXCOORD1;
    float4 Ambient : TEXCOORD2;
    float4 Light : TEXCOORD3;           // w: the side of the surface that faces the light
    float3 View : TEXCOORD4;
    float3 Inscatter : TEXCOORD5;
    float3 Extinction : TEXCOORD6;
    float4 Screen : TEXCOORD7;
};

// rest: the ambient colour, the light, the texture offset, five fog constants, the fog scale, the eye
BumpOutput BumpVertex(BumpInput input, float4 rest[10])
{
    BumpOutput output;
    output.Position = mul(input.Position, WorldTransform);
    output.TexCoord = input.TexCoord + rest[2].xy;
    output.Shadow = 0.0;
    const float3 light = normalize(rest[1].xyz);
    const float3 view = normalize(rest[9].xyz - input.Position.xyz);
    const float3 binormal = cross(input.Normal, input.Tangent.xyz) * input.Tangent.w;
    const Fog fog = GetFog(output.Position.w * rest[8].x, view, light, rest[3], rest[4], rest[5], rest[6], rest[7]);
    output.Ambient = float4(rest[0].rgb * rest[0].a, 1.0) * input.Colour;
    output.Light = float4(dot(input.Tangent.xyz, light), dot(binormal, light), dot(input.Normal, light), 4.0 * dot(input.Normal, light));
    output.View = float3(dot(input.Tangent.xyz, view), dot(binormal, view), dot(input.Normal, view));
    output.Inscatter = fog.Inscatter;
    output.Extinction = fog.Extinction;
    // The picture of the reflection
    output.Screen = float4(0.5 * (output.Position.x + output.Position.w), 0.5 * (output.Position.w - output.Position.y), output.Position.zw);
    return output;
}

BumpOutput BumpShadowedVS(BumpInput input)
{
    float4 rest[10];
    for (int i = 0; i < 10; i++)
        rest[i] = ShadowedRest[i];
    BumpOutput output = BumpVertex(input, rest);
    output.Shadow = mul(input.Position, ShadowedTransform);
    return output;
}

BumpOutput BumpPlainVS(BumpInput input)
{
    float4 rest[10];
    for (int i = 0; i < 10; i++)
        rest[i] = WorldRest[i];
    return BumpVertex(input, rest);
}

float4 BumpPS(BumpOutput input, uniform bool reflective, uniform bool shadowed) : COLOR
{
    const float4 diffuse = tex2D(Sampler0, input.TexCoord);
    const float3 normal = Decode(tex2D(Sampler1, input.TexCoord).xyz);
    const float3 mask = tex2D(Sampler2, input.TexCoord).rgb;
    const float3 light = normalize(input.Light.xyz);
    const float facing = dot(normal, light);
    const float highlight = pow(saturate(dot(2.0 * facing * normal - light, normalize(input.View))), SpecularPower);

    float shadow = 1.0;
    if (shadowed)
    {
        if (reflective)
            shadow = GetShadow(Sampler4, input.Shadow);
        else
            shadow = GetShadow(Sampler3, input.Shadow);
    }
    float3 sun = saturate(facing) * diffuse.rgb * DiffuseColour.rgb + highlight * SpecularColour.rgb * mask * (reflective ? 2.0 : 1.0);
    float3 colour = sun * shadow * saturate(input.Light.w) + diffuse.rgb * input.Ambient.rgb;
    float alpha = diffuse.a * input.Ambient.a;
    if (reflective)
    {
        colour += tex2Dproj(Sampler3, input.Screen).rgb * (alpha * mask.r * 2.0 * SpecularColour.a);
        alpha = 1.0;
    }
    return float4(colour * Brightness * input.Extinction + input.Inscatter, alpha);
}

// ---------------------------------------------------------------------------------------------------- the cars

struct CarInput
{
    float4 Position : POSITION;
    float3 Normal : NORMAL;
    float4 Colour : COLOR0;
    float2 TexCoord : TEXCOORD0;
};

struct CarOutput
{
    float4 Position : POSITION;
    float2 TexCoord : TEXCOORD0;
    float4 Shadow : TEXCOORD1;
    float4 Diffuse : TEXCOORD2;
    float4 Specular : TEXCOORD3;        // w: the strength of the reflection
    float4 Normal : TEXCOORD4;          // w: the strength of the metallic flakes
    float3 View : TEXCOORD5;
    float3 Reflection : TEXCOORD6;
    float3 Local : TEXCOORD7;
    float3 Light : TEXCOORD8;
    float3 Sun : TEXCOORD9;
};

// rest: the eye, least and range of diffuse, specular and reflection, the reflection's and the specular power
CarOutput CarVertex(CarInput input, float4 worldView[3], float4 colours[3], float4 directions[3], float4 rest[9])
{
    CarOutput output;
    output.Position = mul(input.Position, WorldTransform);
    output.TexCoord = input.TexCoord;
    output.Shadow = 0.0;

    const float3 toEye = rest[0].xyz - input.Position.xyz;
    const float3 view = normalize(toEye);
    const float facing = max(dot(view, input.Normal), 0.01);
    const float3 amounts = saturate(float3(dot(input.Normal, directions[0].xyz) + 0.1, dot(input.Normal, directions[1].xyz) + 0.1, dot(input.Normal, directions[2].xyz)));
    const float3 light = float3(dot(amounts, colours[0].xyz), dot(amounts, colours[1].xyz), dot(amounts, colours[2].xyz));
    const float shade = saturate(2.0 * input.Colour.x);

    const float4 paint = float4(rest[2].rgb, CarMaterial.y) * facing + rest[1];
    output.Diffuse = float4(light * shade * paint.rgb, paint.a);
    output.Specular.rgb = pow(facing, rest[8].x) * rest[4].rgb + rest[3].rgb;
    output.Specular.a = pow(facing, rest[7].x) * rest[6].x + rest[5].x;
    output.Specular *= shade;

    const float3 reflected = 2.0 * facing * input.Normal - view;
    output.Reflection = float3(dot(reflected, worldView[0].xyz), dot(reflected, worldView[1].xyz), dot(reflected, worldView[2].xyz));
    // The flakes are only to be seen from close by
    output.Normal = float4(input.Normal, CarMaterial.x * 0.04 * saturate(1.2 - 0.25 * length(toEye)));
    output.View = toEye;
    output.Local = input.Position.xyz * 20.0;
    output.Light = directions[0].xyz;
    output.Sun = float3(colours[0].x, colours[1].x, colours[2].x);
    return output;
}

CarOutput CarShadowedVS(CarInput input)
{
    CarOutput output = CarVertex(input, CarWorldView, CarColours, CarDirections, CarRest);
    output.Shadow = mul(input.Position, CarShadow);
    return output;
}

CarOutput CarPlainVS(CarInput input)
{
    return CarVertex(input, PlainCarWorldView, PlainCarColours, PlainCarDirections, PlainCarRest);
}

float4 CarColour(CarOutput input, float4 diffuse, float4 reflection, float shadow)
{
    const float3 flakes = tex3D(Flakes, input.Local).xyz * 2.0 - 1.0;
    const float3 normal = normalize(normalize(input.Normal.xyz) + flakes * input.Normal.w);
    const float3 mirrored = 2.0 * dot(normal, input.Light) * normal - input.Light;
    const float towards = saturate(dot(mirrored, normalize(input.View)));
    const float highlight = pow(towards, CarSpecular.x) + 5.0 * CarSpecular.y * pow(towards, 80.0 * CarSpecular.x);

    const float3 specular = highlight * input.Sun * input.Diffuse.a * input.Specular.rgb * shadow;
    const float3 shaded = ShadowColour.rgb + (1.0 - ShadowColour.rgb) * shadow;
    const float3 mirror = reflection.rgb * (0.5 + reflection.a * CarSpecular.z) * input.Specular.a * input.Diffuse.a;
    return float4((input.Diffuse.rgb * diffuse.rgb + specular) * shaded + mirror, diffuse.a * input.Diffuse.a);
}

float4 CarShadowedPS(CarOutput input) : COLOR
{
    return CarColour(input, tex2D(Sampler0, input.TexCoord), texCUBE(Cube1, input.Reflection), GetShadow(Sampler2, input.Shadow));
}

float4 CarPlainPS(CarOutput input) : COLOR
{
    return CarColour(input, tex2D(Sampler1, input.TexCoord), texCUBE(Cube0, input.Reflection), 1.0);
}

#define TECHNIQUE(name, vertex, pixel) technique name { pass P0 { VertexShader = compile vs_3_0 vertex; PixelShader = compile ps_3_0 pixel; } }
TECHNIQUE(World, WorldPlainVS(), WorldPS(false))
TECHNIQUE(WorldShadowed, WorldShadowedVS(), WorldPS(true))
TECHNIQUE(Tree, TreeVS(), TreePS())
TECHNIQUE(Window, WindowPlainVS(), WindowPlainPS())
TECHNIQUE(WindowShadowed, WindowShadowedVS(), WindowShadowedPS())
TECHNIQUE(Bump, BumpPlainVS(), BumpPS(false, false))
TECHNIQUE(BumpShadowed, BumpShadowedVS(), BumpPS(false, true))
TECHNIQUE(Reflect, BumpPlainVS(), BumpPS(true, false))
TECHNIQUE(ReflectShadowed, BumpShadowedVS(), BumpPS(true, true))
TECHNIQUE(Car, CarPlainVS(), CarPlainPS())
TECHNIQUE(CarShadowed, CarShadowedVS(), CarShadowedPS())
