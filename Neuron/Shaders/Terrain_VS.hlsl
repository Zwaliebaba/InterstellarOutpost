/*
 * Terrain_VS.hlsl - 3D world vertex shader.
 *
 * Model-space vertices are transformed by the Transform-stack modelview
 * matrix, then by a standard perspective projection matrix. The projection is
 * off-centre: it carries the projection centre (rendSurface xcentre/ycentre),
 * which button renders move away from the viewport centre. SetWorldProjection
 * builds the matrix; depth is standard hyperbolic (z/w).
 *
 * Root signature (shared with the UI path):
 *   b0 : WorldConstants   t0 : diffuse texture   s0 : sampler
 */

cbuffer WorldConstants : register(b0)
{
    row_major float4x4 ModelView;   // Transform-stack matrix at draw time
    row_major float4x4 Projection;  // off-centre perspective (SetWorldProjection)
    float  AlphaRef;                // opaque draws clip texels below this alpha
    float3 _pad;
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
};

VSOutput main(VSInput input)
{
    VSOutput output;

    float4 eye = mul(float4(input.pos, 1.0f), ModelView);
    output.pos      = mul(eye, Projection);
    output.color    = input.diffuse;
    output.uv       = input.uv;
    output.alphaRef = AlphaRef;
    return output;
}
