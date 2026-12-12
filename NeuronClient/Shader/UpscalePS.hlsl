// Shows the view at the zoom's scale, covering the window (ADR-009). The internal image is opaque, so scaling it is
// plain resampling: there are no transparent edges to fringe.
//
// Enlarging (an art pixel covers a window pixel or more): sharp bilinear. Inside an art pixel the colour is flat; where
// two meet, they blend across one window pixel. At a whole-number scale every window pixel lies inside one art pixel,
// so the result is exactly the nearest-neighbour image of ADR-002.
//
// Shrinking (zoomed out past one art pixel per window pixel): the art pixels under each window pixel are averaged, a box
// of up to MAX_TAPS bilinear taps a side. Further out than that, detail starts to alias.

cbuffer UpscaleConstants : register(b0)
{
  float g_windowPixelsPerArtPixel;
  int g_offsetXPixels; // where the image's top-left corner lands: zero or negative, as the view covers the window
  int g_offsetYPixels;
  uint g_viewWidthPixels; // the part of the internal image drawn this frame, from its top-left corner
  uint g_viewHeightPixels;
};

Texture2D<float4> g_textures[128] : register(t0, space1); // slot 0 is the internal image
SamplerState g_linear : register(s0);

static const int MAX_TAPS = 4;

float3 SampleArt(float2 _artPixels, float2 _imagePixels, float2 _viewPixels)
{
  // Never past the view's edge pixels: what lies beyond them was not drawn this frame.
  const float2 clampedPixels = clamp(_artPixels, 0.5f, _viewPixels - 0.5f);
  return g_textures[0].SampleLevel(g_linear, clampedPixels / _imagePixels, 0.0f).rgb;
}

float4 main(float4 _position : SV_Position) : SV_Target
{
  uint imageWidthPixels = 0;
  uint imageHeightPixels = 0;
  g_textures[0].GetDimensions(imageWidthPixels, imageHeightPixels);
  const float2 imagePixels = float2(imageWidthPixels, imageHeightPixels);
  const float2 viewPixels = float2(g_viewWidthPixels, g_viewHeightPixels);
  const float scale = g_windowPixelsPerArtPixel;

  // The window pixel's centre, in art pixels of the view.
  const float2 artPixels = (_position.xy - float2(g_offsetXPixels, g_offsetYPixels)) / scale;

  if (scale >= 1.0f)
  {
    const float2 leftCenter = floor(artPixels - 0.5f) + 0.5f; // the centre of the art pixel at or before this point
    const float2 blend = saturate((artPixels - leftCenter - 0.5f) * scale + 0.5f);
    return float4(SampleArt(leftCenter + blend, imagePixels, viewPixels), 1.0f);
  }

  const float footprintArtPixels = 1.0f / scale;
  const int taps = min(int(ceil(footprintArtPixels)), MAX_TAPS);
  const float stepArtPixels = footprintArtPixels / float(taps);
  const float2 firstArtPixels = artPixels - 0.5f * footprintArtPixels + 0.5f * stepArtPixels;
  float3 sum = float3(0.0f, 0.0f, 0.0f);
  [loop] for (int row = 0; row < taps; ++row)
  {
    [loop] for (int column = 0; column < taps; ++column)
    {
      sum += SampleArt(firstArtPixels + float2(column, row) * stepArtPixels, imagePixels, viewPixels);
    }
  }
  return float4(sum / float(taps * taps), 1.0f);
}
