/*
 * CMO_VS.hlsl - static CMO mesh vertex shader.
 *
 * Transforms a model-space vertex by the per-object world matrix and the
 * shared world camera's view-projection (GetWorldCamera), so a CMO mesh
 * renders in the same scene as the terrain/PIE path. The world-space normal
 * is passed through for per-pixel lighting in CMO_PS.
 *
 * Root signature:
 *   b0 : CMOConstants
 */

cbuffer CMOConstants : register(b0)
{
    row_major float4x4 World;     // per-object placement
    row_major float4x4 ViewProj;  // world camera view * projection
    float4 LightDir;              // xyz: normalized direction TO the light
    float4 LightColor;
    float4 AmbientColor;
    float4 MatDiffuse;
    float4 MatAmbient;
    float4 MatEmissive;
    float4 Tint;                  // per-object colour * alpha
    float4 RenderFlags;           // x: unlit, y: alpha-test
};

struct VSInput
{
    float3 pos    : POSITION;
    float3 normal : NORMAL;
    float4 color  : COLOR0;
    float2 uv     : TEXCOORD0;
};

struct VSOutput
{
    float4 pos    : SV_Position;
    float3 normal : NORMAL;  // world space
    float4 color  : COLOR0;
    float2 uv     : TEXCOORD0;
};

VSOutput main(VSInput input)
{
    VSOutput output;

    float4 worldPos = mul(float4(input.pos, 1.0f), World);
    output.pos      = mul(worldPos, ViewProj);
    output.normal   = mul(input.normal, (float3x3)World);
    output.color    = input.color;
    output.uv       = input.uv;
    return output;
}
