/*
 * Terrain_VS.hlsl - 3D world vertex shader (DX12 migration, Phase 3).
 * See dx12-migration.md.
 *
 * The GPU 3D pipeline: model-space vertices are transformed by the
 * Transform-stack modelview matrix here, then projected with the same
 * focal-length / screen-centre maths the DX9 path did on the CPU
 * (Transform::Project):
 *
 *   eye      = modelPos * ModelView          (row-vector convention)
 *   screen.x = centreX + eye.x*perspX/eye.z
 *   screen.y = centreY - eye.y*perspY/eye.z
 *
 * The projection centre (centreX/Y) is independent of the viewport size, so
 * the screen->clip conversion cannot be folded into a simple scale. The C++
 * side (SetWorldProjection) collapses centre + focal length + viewport into
 * four coefficients, leaving the homogeneous clip position as:
 *
 *   pos.x = eye.x*Proj.x + eye.z*Proj.y
 *   pos.y = eye.y*Proj.z + eye.z*Proj.w
 *   pos.z = eye.z*eye.z*DepthScale         (ndc.z = eye.z*DepthScale)
 *   pos.w = eye.z                          (rasterizer divides by w)
 *
 * Root signature (shared with the UI path):
 *   b0 : WorldConstants   t0 : diffuse texture   s0 : sampler
 */

cbuffer WorldConstants : register(b0)
{
    row_major float4x4 ModelView;  // Transform-stack matrix at draw time
    float4 Proj;                   // x,y: X coeffs   z,w: Y coeffs
    float  DepthScale;             // ndc.z = eye.z * DepthScale
    float  AlphaRef;               // opaque draws clip texels below this alpha
    float  FogStart;               // eye.z where fog begins (factor 1, no fog)
    float  FogEnd;                 // eye.z where fog is full (factor 0)
    float4 FogColor;               // rgb: fog colour   a: fog enabled (0/1)
};

struct VSInput
{
    float3 pos     : POSITION;
    float4 diffuse : COLOR0;
    float2 uv      : TEXCOORD0;
};

struct VSOutput
{
    float4 pos      : SV_Position;
    float4 color    : COLOR0;
    float2 uv       : TEXCOORD0;
    float  alphaRef : TEXCOORD1;
    float4 fog      : TEXCOORD2;   // rgb: fog colour   a: fog factor (1 = clear)
};

VSOutput main(VSInput input)
{
    VSOutput output;

    float4 eye = mul(float4(input.pos, 1.0f), ModelView);
    float ez = eye.z;

    // Homogeneous clip position; the rasterizer divides by w = ez and
    // interpolates uv perspective-correctly.
    output.pos = float4(eye.x * Proj.x + ez * Proj.y,
                        eye.y * Proj.z + ez * Proj.w,
                        ez * ez * DepthScale,
                        ez);
    // Linear distance fog from eye-space depth: clear at FogStart, full fog
    // colour by FogEnd. FogColor.a gates it, so a fog-disabled frame leaves
    // the factor at 1 and the pixel shader's lerp is a pass-through.
    float fogFactor = 1.0f;
    if (FogColor.a > 0.0f)
        fogFactor = saturate((FogEnd - ez) / (FogEnd - FogStart));

    output.color    = input.diffuse;
    output.uv       = input.uv;
    output.alphaRef = AlphaRef;
    output.fog      = float4(FogColor.rgb, fogFactor);
    return output;
}
