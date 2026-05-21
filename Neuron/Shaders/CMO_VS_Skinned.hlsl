/*
 * CMO_VS_Skinned.hlsl - skinned CMO mesh vertex shader.
 *
 * Like CMO_VS but transforms a bind-pose position and normal by a per-vertex
 * blend of up to four bone matrices (the palette built by
 * CMO::EvaluateClip / EvaluateBindPose) before the per-object world matrix
 * and the world camera's view-projection. The two vertex streams come
 * straight from the .cmo file:
 *   slot 0 : CMO::Vertex          (POSITION/NORMAL/COLOR)
 *   slot 1 : CMO::SkinningVertex  (BLENDINDICES/BLENDWEIGHT)
 *
 * Root signature:
 *   b0 : CMOConstants    b1 : BonePalette
 */

cbuffer CMOConstants : register(b0)
{
    row_major float4x4 World;
    row_major float4x4 ViewProj;
    float4 LightDir;
    float4 LightColor;
    float4 AmbientColor;
    float4 MatDiffuse;
    float4 MatAmbient;
    float4 MatEmissive;
    float4 Tint;
    float4 RenderFlags;
};

// Upper bound on the bone count per skinned mesh. The C++ side caps the
// palette upload to this many entries.
#define CMO_MAX_BONES 96

cbuffer BonePalette : register(b1)
{
    row_major float4x4 Bones[CMO_MAX_BONES];
};

struct VSInput
{
    float3 pos         : POSITION;
    float3 normal      : NORMAL;
    float4 color       : COLOR0;
    float2 uv          : TEXCOORD0;
    uint4  boneIndices : BLENDINDICES;
    float4 boneWeights : BLENDWEIGHT;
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
    // Linear blend of skin matrices weighted per influence.
    float4x4 skin = Bones[input.boneIndices.x] * input.boneWeights.x
                  + Bones[input.boneIndices.y] * input.boneWeights.y
                  + Bones[input.boneIndices.z] * input.boneWeights.z
                  + Bones[input.boneIndices.w] * input.boneWeights.w;

    float4 skinnedPos    = mul(float4(input.pos, 1.0f), skin);
    float3 skinnedNormal = mul(input.normal, (float3x3)skin);

    float4 worldPos = mul(skinnedPos, World);

    VSOutput output;
    output.pos    = mul(worldPos, ViewProj);
    output.normal = mul(skinnedNormal, (float3x3)World);
    output.color  = input.color;
    output.uv     = input.uv;
    return output;
}
