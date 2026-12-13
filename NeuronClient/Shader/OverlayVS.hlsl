// Places one overlay rectangle per instance in the window, after the upscale (ADR-021). A texture rectangle is stretched
// over it without filtering: the pixel shader reads one texel per pixel with Load.

struct OverlayInstance // Neuron::OverlayInstance, 44 bytes
{
  int2 positionPixels;
  uint2 sizePixels;
  uint2 texel;
  uint2 texelSize;
  uint textureSlot;
  uint colorBgra;
  uint rampIndex;
};

struct OverlayVertex
{
  float4 position : SV_Position;
  float2 texel : TEXCOORD0;
  nointerpolation uint textureSlot : TEXTURE_SLOT;
  nointerpolation float4 color : COLOR0;
  nointerpolation uint rampIndex : RAMP_INDEX;
};

cbuffer OverlayConstants : register(b0)
{
  float2 g_windowSizePixels;
};

StructuredBuffer<OverlayInstance> g_instances : register(t0, space0);

OverlayVertex main(uint _vertexId : SV_VertexID, uint _instanceId : SV_InstanceID)
{
  const OverlayInstance overlay = g_instances[_instanceId];

  // A four-vertex strip: (0,0), (1,0), (0,1), (1,1).
  const float2 corner = float2(float(_vertexId & 1u), float(_vertexId >> 1u));
  const float2 pixel = float2(overlay.positionPixels) + corner * float2(overlay.sizePixels);

  OverlayVertex output;
  output.position = float4(pixel / g_windowSizePixels * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f);
  output.texel = float2(overlay.texel) + corner * float2(overlay.texelSize);
  output.textureSlot = overlay.textureSlot;
  output.rampIndex = overlay.rampIndex;
  output.color = float4(float((overlay.colorBgra >> 16u) & 0xFFu), float((overlay.colorBgra >> 8u) & 0xFFu), float(overlay.colorBgra & 0xFFu),
                        float(overlay.colorBgra >> 24u)) / 255.0f;
  return output;
}
