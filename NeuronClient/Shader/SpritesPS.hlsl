// Fetches one texel per pixel with Load: there is no sampler, so there is no filtering (ADR-002).

struct SpriteVertex
{
  float4 position : SV_Position;
  float2 texel : TEXCOORD0;
  nointerpolation uint textureSlot : TEXTURE_SLOT;
  nointerpolation float4 color : COLOR0;
};

static const uint SOLID_COLOR_SLOT = 0xFFFFFFFFu;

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
  return texel;
}
