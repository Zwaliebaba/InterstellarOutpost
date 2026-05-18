/*
 * Terrain_VS.hlsl - 3D world vertex shader (DX12 migration, Phase 3).
 * See dx12-migration.md.
 *
 * The GPU 3D pipeline: model-space vertices are transformed by the
 * Transform-stack modelview matrix here, then projected with the same
 * focal-length / screen-centre maths the DX9 path did on the CPU
 * (Transform::Project) -- expressed as a homogeneous SV_Position so the
 * rasterizer does the perspective divide and perspective-correct texturing.
 *
 *   eye   = modelPos * ModelView          (row-vector convention)
 *   ndc.x = eye.x * perspX / (xcentre*eye.z)
 *   ndc.y = eye.y * perspY / (ycentre*eye.z)
 *   ndc.z = eye.z * DepthScale
 * SV_Position = float4(ndc.xyz, 1) * eye.z   (rasterizer divides by w = eye.z)
 *
 * Root signature (shared with the UI path):
 *   b0 : WorldConstants   t0 : diffuse texture   s0 : sampler
 */

cbuffer WorldConstants : register(b0)
{
    row_major float4x4 ModelView;  // Transform-stack matrix at draw time
    float ProjScaleX;              // perspX / xcentre
    float ProjScaleY;              // perspY / ycentre
    float DepthScale;              // 1 / maxZ  -> ndc.z in [0,1]
    float _pad;
};

struct VSInput
{
    float3 pos     : POSITION;
    float4 diffuse : COLOR0;
    float2 uv      : TEXCOORD0;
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

    float4 eye = mul(float4(input.pos, 1.0f), ModelView);
    float ez = eye.z;

    // ndc * w, with w = ez: the rasterizer divides by w to recover ndc and
    // interpolates uv perspective-correctly.
    output.pos = float4(eye.x * ProjScaleX,
                        eye.y * ProjScaleY,
                        ez * ez * DepthScale,
                        ez);
    output.color = input.diffuse;
    output.uv    = input.uv;
    return output;
}
