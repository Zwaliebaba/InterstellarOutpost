/*
 * CMO_PS.hlsl - lit, textured CMO mesh pixel shader.
 *
 * One directional light plus a constant ambient term, evaluated per pixel
 * from the interpolated world-space normal, then modulated by the material
 * diffuse texture. CMO meshes render two-sided, so the normal is flipped
 * toward the viewer on back faces and lighting stays correct regardless of
 * triangle winding.
 *
 * Opaque draws alpha-test the texel -- the DX9 colour-key / DDS-cutout
 * equivalent (Terrain_PS does the same with a per-draw alphaRef; CMO uses
 * a fixed 0.5 since the static path has no blended materials yet).
 *
 * Root signature:
 *   b0 : CMOConstants    t0 : diffuse map    s0 : sampler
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

Texture2D    DiffuseMap     : register(t0);
SamplerState DiffuseSampler : register(s0);

struct PSInput
{
    float4 pos     : SV_Position;
    float3 normal  : NORMAL;
    float4 color   : COLOR0;
    float2 uv      : TEXCOORD0;
    bool   isFront : SV_IsFrontFace;
};

float4 main(PSInput input) : SV_Target
{
    float4 texColor = DiffuseMap.Sample(DiffuseSampler, input.uv);
    clip(texColor.a - 0.5);

    float3 n = normalize(input.normal);
    if (!input.isFront)
        n = -n;

    float ndotl = saturate(dot(n, LightDir.xyz));

    float3 ambient = AmbientColor.rgb * MatAmbient.rgb;
    float3 diffuse = LightColor.rgb * MatDiffuse.rgb * ndotl;
    float3 lit = MatEmissive.rgb + ambient + diffuse;

    return float4(lit, MatDiffuse.a) * input.color * texColor;
}
