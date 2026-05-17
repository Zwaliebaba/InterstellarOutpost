/*
 * UI_VS.hlsl - 2D / UI vertex shader (DX12 migration, Phase 1).
 * See dx12-migration.md.
 *
 * Replaces the DX9 fixed-function D3DFVF_XYZRHW path: vertices arrive in
 * screen-pixel space and are transformed to clip space here with a simple
 * scale + bias (no matrix, so no row/column-major packing ambiguity).
 *
 * Root signature bindings (the C++ root signature in Phase 1b must match):
 *   b0 : UIConstants - viewport scale/bias for pixel -> clip space
 *
 * Vertex input layout (matches TransformedVertex in IRenderBackend.h):
 *   POSITION  R32G32B32A32_FLOAT  x,y in pixels; z depth; w = rhw (unused)
 *   COLOR0    B8G8R8A8_UNORM      diffuse  (ARGB32)
 *   COLOR1    B8G8R8A8_UNORM      specular (ARGB32, currently unused)
 *   TEXCOORD0 R32G32_FLOAT        u,v
 */

cbuffer UIConstants : register(b0)
{
    // xy: 2 / viewport size   zw: clip-space bias (-1, +1)
    float4 ViewportScaleBias;
};

struct VSInput
{
    float4 pos      : POSITION;
    float4 diffuse  : COLOR0;
    float4 specular : COLOR1;
    float2 uv       : TEXCOORD0;
};

struct VSOutput
{
    float4 pos   : SV_Position;
    float4 color : COLOR0;
    float2 uv    : TEXCOORD0;
};

VSOutput main(VSInput input)
{
    VSOutput output;
    output.pos = float4(input.pos.x * ViewportScaleBias.x + ViewportScaleBias.z,
                        input.pos.y * ViewportScaleBias.y + ViewportScaleBias.w,
                        input.pos.z, 1.0f);
    output.color = input.diffuse;
    output.uv    = input.uv;
    return output;
}
