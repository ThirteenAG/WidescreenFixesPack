Texture2D Source : register(t0);
Texture2D Depth : register(t1);
SamplerState Linear : register(s0);
SamplerState Point : register(s1);

cbuffer Frame : register(b0)
{
    float3 Sun;             // direction to the sun in view space
    float OuterAngle;       // cosine of the angle where the light ends
    float2 Tangents;        // of half the field of view
    float InnerAngle;       // cosine of the angle of full light
    float AspectRatio;
    float2 SunPosition;     // on the picture
    float RayStep;          // the part of the way to the sun a sample covers
    float RayDecay;
    float2 HalfTexel;       // of the scene
    float Disc;             // brightness of the sun
    float Strength;
};
