// Shows the internal image at a whole-number scale, covering the window (ADR-008). Load again: no filtering (ADR-002).

cbuffer UpscaleConstants : register(b0)
{
  uint g_scale;
  int g_offsetXPixels; // where the image's top-left corner lands: zero or negative, as the image covers the window
  int g_offsetYPixels;
};

Texture2D<float4> g_textures[128] : register(t0, space1); // slot 0 is the internal image

float4 main(float4 _position : SV_Position) : SV_Target
{
  const int2 relativePixels = int2(floor(_position.xy)) - int2(g_offsetXPixels, g_offsetYPixels);
  if (relativePixels.x < 0 || relativePixels.y < 0)
  {
    return float4(0.0f, 0.0f, 0.0f, 1.0f);
  }
  const int2 sourcePixels = relativePixels / int(g_scale);
  uint viewWidthPixels = 0;
  uint viewHeightPixels = 0;
  g_textures[0].GetDimensions(viewWidthPixels, viewHeightPixels);
  if (sourcePixels.x >= int(viewWidthPixels) || sourcePixels.y >= int(viewHeightPixels))
  {
    return float4(0.0f, 0.0f, 0.0f, 1.0f);
  }
  return float4(g_textures[0].Load(int3(sourcePixels, 0)).rgb, 1.0f);
}
