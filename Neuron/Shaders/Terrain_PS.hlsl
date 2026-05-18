/*
 * Terrain_PS.hlsl - 3D world pixel shader (DX12 migration, Phase 3).
 * See dx12-migration.md.
 *
 * Modulates the interpolated vertex colour (carrying the CPU-side terrain
 * illumination for now) by the texture sample. Opaque draws alpha-test the
 * texel against alphaRef -- the DX9 colour-key / DDS-cutout equivalent
 * (D3DRS_ALPHATESTENABLE on TRANS_DECAL); blended draws pass alphaRef 0.
 * Fog and GPU-side lighting are layered on in a later Phase 3 step.
 *
 * Root signature (shared with the UI path):
 *   t0 : diffuse texture   s0 : sampler
 */

Texture2D    DiffuseTexture : register(t0);
SamplerState DiffuseSampler : register(s0);

struct PSInput
{
    float4 pos      : SV_Position;
    float4 color    : COLOR0;
    float2 uv       : TEXCOORD0;
    float  alphaRef : TEXCOORD1;
};

float4 main(PSInput input) : SV_Target
{
    float4 texColor = DiffuseTexture.Sample(DiffuseSampler, input.uv);
    clip(texColor.a - input.alphaRef);
    return input.color * texColor;
}
