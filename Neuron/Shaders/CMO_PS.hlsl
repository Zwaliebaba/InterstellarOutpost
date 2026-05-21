/*
 * CMO_PS.hlsl - textured CMO mesh pixel shader.
 *
 * Two render modes, selected by RenderFlags.x:
 *   - Lit (0): one directional light + constant ambient, per-pixel from the
 *     world-space normal, modulated by the material diffuse texture. Used for
 *     opaque world geometry (structures, droids, features). Meshes are
 *     two-sided so the normal is flipped toward the viewer on back faces.
 *   - Unlit (1): the texture is passed straight through, modulated only by
 *     the per-object Tint. Used for the additive/translucent FX the legacy
 *     renderer drew flat (smoke, flashes, glows, the landing lights).
 *
 * RenderFlags.y enables the colour-key / DDS-cutout alpha test. It's on for
 * opaque draws and off for blended FX, whose soft alpha edges are handled by
 * the blend (a hard 0.5 cut would chop them).
 *
 * Tint carries the legacy per-object colour*alpha (FX fade/tint); it's white
 * for lit world draws.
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
    float4 Tint;
    float4 RenderFlags;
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

    if (RenderFlags.y > 0.5f)
        clip(texColor.a - 0.5f);

    float4 base;
    if (RenderFlags.x > 0.5f)
    {
        base = texColor;            // unlit FX
    }
    else
    {
        float3 n = normalize(input.normal);
        if (!input.isFront)
            n = -n;

        float ndotl = saturate(dot(n, LightDir.xyz));

        float3 ambient = AmbientColor.rgb * MatAmbient.rgb;
        float3 diffuse = LightColor.rgb * MatDiffuse.rgb * ndotl;
        float3 lit = MatEmissive.rgb + ambient + diffuse;

        base = float4(lit, MatDiffuse.a) * texColor;
    }

    return base * Tint * input.color;
}
