/*
 * CMO_PS.hlsl - lit CMO mesh pixel shader.
 *
 * One directional light plus a constant ambient term, evaluated per pixel
 * from the interpolated world-space normal. CMO meshes render two-sided, so
 * the normal is flipped toward the viewer on back faces and lighting stays
 * correct regardless of triangle winding. Material textures are not sampled
 * yet -- shading uses the material and vertex colours only.
 *
 * Root signature:
 *   b0 : CMOConstants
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
};

struct PSInput
{
    float4 pos     : SV_Position;
    float3 normal  : NORMAL;
    float4 color   : COLOR0;
    bool   isFront : SV_IsFrontFace;
};

float4 main(PSInput input) : SV_Target
{
    float3 n = normalize(input.normal);
    if (!input.isFront)
        n = -n;

    float ndotl = saturate(dot(n, LightDir.xyz));

    float3 ambient = AmbientColor.rgb * MatAmbient.rgb;
    float3 diffuse = LightColor.rgb * MatDiffuse.rgb * ndotl;
    float3 lit = MatEmissive.rgb + ambient + diffuse;

    return float4(lit, MatDiffuse.a) * input.color;
}
