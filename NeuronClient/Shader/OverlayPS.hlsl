// Colours one overlay pixel (ADR-021). Art texels are fully opaque or fully transparent; glyph texels are white with
// DirectWrite's coverage as alpha, and the pipeline blends by that alpha. Texels are read with Load: no sampler, so no
// filtering, and a stretched rectangle repeats whole texels.

struct OverlayVertex
{
  float4 position : SV_Position;
  float2 texel : TEXCOORD0;
  nointerpolation uint textureSlot : TEXTURE_SLOT;
  nointerpolation float4 color : COLOR0;
  nointerpolation uint rampIndex : RAMP_INDEX;
};

static const uint SOLID_COLOR_SLOT = 0xFFFFFFFFu;

// The colour ramps, as SpritesPS.hlsl reads them (Neuron::ColorRamp, ADR-018).
cbuffer RampConstants : register(b1) // Neuron::RAMP_CONSTANT_WORDS values
{
  uint4 g_sourceRamp;
  uint4 g_replacementRamps[8]; // Neuron::MAX_REPLACEMENT_RAMPS
};

Texture2D<float4> g_textures[128] : register(t0, space1); // Neuron::TEXTURE_TABLE_SIZE

// The same swap as SpritesPS.hlsl: a texel exactly on a step of the source ramp becomes that step of the instance's ramp.
float3 SwapRamp(float3 _rgb, uint _rampIndex)
{
  const uint3 channels = uint3(_rgb * 255.0f + 0.5f);
  const uint rgb = (channels.r << 16u) | (channels.g << 8u) | channels.b;
  const uint4 isStep = uint4(g_sourceRamp == uint4(rgb, rgb, rgb, rgb));
  if (!any(isStep))
  {
    return _rgb;
  }
  const uint step = isStep.y != 0u ? 1u : (isStep.z != 0u ? 2u : (isStep.w != 0u ? 3u : 0u));
  const uint swapped = g_replacementRamps[_rampIndex - 1u][step];
  return float3(float((swapped >> 16u) & 0xFFu), float((swapped >> 8u) & 0xFFu), float(swapped & 0xFFu)) / 255.0f;
}

float4 main(OverlayVertex _input) : SV_Target
{
  if (_input.textureSlot == SOLID_COLOR_SLOT)
  {
    return _input.color;
  }
  const float4 texel = g_textures[NonUniformResourceIndex(_input.textureSlot)].Load(int3(floor(_input.texel), 0));
  if (texel.a == 0.0f)
  {
    discard;
  }
  const float3 rgb = _input.rampIndex == 0u ? texel.rgb : SwapRamp(texel.rgb, _input.rampIndex);
  return float4(rgb, texel.a) * _input.color;
}
