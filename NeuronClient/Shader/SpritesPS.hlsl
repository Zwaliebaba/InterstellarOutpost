// Fetches one texel per pixel with Load: there is no sampler, so there is no filtering (ADR-002). The texel's straight
// alpha goes out with it and the pipeline blends by it; a texel at alpha 0 is discarded.

struct SpriteVertex
{
  float4 position : SV_Position;
  float2 texel : TEXCOORD0;
  nointerpolation uint textureSlot : TEXTURE_SLOT;
  nointerpolation float4 color : COLOR0;
  nointerpolation uint rampIndex : RAMP_INDEX;
};

static const uint SOLID_COLOR_SLOT = 0xFFFFFFFFu;

// The colour ramps (Neuron::ColorRamp, ADR-018). Each step is 0x00RRGGBB. Row 0 of the replacements is rampIndex 1.
cbuffer RampConstants : register(b1) // Neuron::RAMP_CONSTANT_WORDS values
{
  uint4 g_sourceRamp;
  uint4 g_replacementRamps[8]; // Neuron::MAX_REPLACEMENT_RAMPS
};

Texture2D<float4> g_textures[128] : register(t0, space1); // Neuron::TEXTURE_TABLE_SIZE

float4 main(SpriteVertex _input) : SV_Target
{
  if (_input.textureSlot == SOLID_COLOR_SLOT)
  {
    return _input.color;
  }

  // The quad is pixel-aligned, so each pixel centre interpolates to a texel centre: floor gives that texel exactly.
  const float4 texel = g_textures[NonUniformResourceIndex(_input.textureSlot)].Load(int3(floor(_input.texel), 0));
  if (texel.a == 0.0f)
  {
    discard;
  }
  if (_input.rampIndex == 0u)
  {
    return texel;
  }

  // A UNORM8 texel n arrives as n / 255, so floor(x * 255 + 0.5) is n exactly: the match is within half an 8-bit step per
  // channel, which for 8-bit colours is equality (Neuron::MatchRampStep).
  const uint3 channels = uint3(texel.rgb * 255.0f + 0.5f);
  const uint rgb = (channels.r << 16u) | (channels.g << 8u) | channels.b;
  const uint4 isStep = uint4(g_sourceRamp == uint4(rgb, rgb, rgb, rgb));
  if (!any(isStep))
  {
    return texel;
  }
  const uint step = isStep.y != 0u ? 1u : (isStep.z != 0u ? 2u : (isStep.w != 0u ? 3u : 0u));
  const uint swapped = g_replacementRamps[_input.rampIndex - 1u][step];
  return float4(float3(float((swapped >> 16u) & 0xFFu), float((swapped >> 8u) & 0xFFu), float(swapped & 0xFFu)) / 255.0f, texel.a);
}
