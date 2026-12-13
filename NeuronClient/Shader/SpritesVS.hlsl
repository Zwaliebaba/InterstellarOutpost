// Places one sprite quad per instance, 1:1 in the internal image (ADR-002).

struct SpriteInstance // Neuron::SpriteInstance, 36 bytes
{
  int2 positionPixels;
  uint2 sizePixels;
  uint2 texel;
  uint textureSlot;
  uint colorBgra;
  uint rampWord; // the low byte is rampIndex; the rest is padding
};

struct SpriteVertex
{
  float4 position : SV_Position;
  float2 texel : TEXCOORD0;
  nointerpolation uint textureSlot : TEXTURE_SLOT;
  nointerpolation float4 color : COLOR0;
  nointerpolation uint rampIndex : RAMP_INDEX;
};

cbuffer SpriteConstants : register(b0)
{
  float2 g_targetSizePixels;
};

StructuredBuffer<SpriteInstance> g_instances : register(t0, space0);

SpriteVertex main(uint _vertexId : SV_VertexID, uint _instanceId : SV_InstanceID)
{
  const SpriteInstance sprite = g_instances[_instanceId];

  // A four-vertex strip: (0,0), (1,0), (0,1), (1,1).
  const float2 corner = float2(float(_vertexId & 1u), float(_vertexId >> 1u));
  const float2 sizePixels = float2(sprite.sizePixels);
  const float2 pixel = float2(sprite.positionPixels) + corner * sizePixels;

  SpriteVertex output;
  output.position = float4(pixel / g_targetSizePixels * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f);
  output.texel = float2(sprite.texel) + corner * sizePixels;
  output.textureSlot = sprite.textureSlot;
  output.rampIndex = sprite.rampWord & 0xFFu;
  output.color = float4(float((sprite.colorBgra >> 16u) & 0xFFu), float((sprite.colorBgra >> 8u) & 0xFFu), float(sprite.colorBgra & 0xFFu),
                        float(sprite.colorBgra >> 24u)) / 255.0f;
  return output;
}
