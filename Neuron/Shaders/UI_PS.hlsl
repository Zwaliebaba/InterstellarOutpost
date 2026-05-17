/*
 * UI_PS.hlsl - 2D / UI pixel shader (DX12 migration, Phase 1).
 * See dx12-migration.md.
 *
 * Modulates the interpolated vertex colour by a texture sample. Untextured
 * draws bind a 1x1 opaque-white texture, so this single shader covers both
 * the textured and untextured DX9 paths with no branch.
 *
 * Root signature bindings (the C++ root signature in Phase 1b must match):
 *   t0 : diffuse texture
 *   s0 : sampler
 */

Texture2D    DiffuseTexture : register(t0);
SamplerState DiffuseSampler : register(s0);

struct PSInput
{
    float4 pos   : SV_Position;
    float4 color : COLOR0;
    float2 uv    : TEXCOORD0;
};

float4 main(PSInput input) : SV_Target
{
    return input.color * DiffuseTexture.Sample(DiffuseSampler, input.uv);
}
