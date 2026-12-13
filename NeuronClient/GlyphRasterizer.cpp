#include "pch.h"

#include "GlyphRasterizer.h"

#include "GraphicsDevice.h"

#include <array>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace Neuron
{

namespace
{

/// The system's own UI text face, from the non-client metrics: what Windows itself draws message boxes in.
std::wstring SystemMessageFamily()
{
  NONCLIENTMETRICSW metrics{};
  metrics.cbSize = sizeof(metrics);
  if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, metrics.cbSize, &metrics, 0) == FALSE)
  {
    return {};
  }
  return metrics.lfMessageFont.lfFaceName;
}

} // namespace

bool GlyphRasterizer::Create(std::string& _outError)
{
  const HRESULT result =
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory2), reinterpret_cast<IUnknown**>(m_factory.GetAddressOf()));
  if (FAILED(result))
  {
    _outError = "DWriteCreateFactory failed: " + HresultText(result);
    return false;
  }
  return true;
}

bool GlyphRasterizer::Rasterize(const FontRequest& _request, GlyphAtlas& _outAtlas, std::wstring& _outFamilyName,
                                std::string& _outError) const
{
  ComPtr<IDWriteFontCollection> collection;
  HRESULT result = m_factory->GetSystemFontCollection(&collection, FALSE);
  if (FAILED(result))
  {
    _outError = "GetSystemFontCollection failed: " + HresultText(result);
    return false;
  }

  // The family asked for, else the system's message font, else whatever the collection holds first.
  UINT32 familyIndex = 0;
  BOOL exists = FALSE;
  _outFamilyName = _request.familyName;
  result = collection->FindFamilyName(_outFamilyName.c_str(), &familyIndex, &exists);
  if (SUCCEEDED(result) && exists == FALSE)
  {
    _outFamilyName = SystemMessageFamily();
    result = collection->FindFamilyName(_outFamilyName.c_str(), &familyIndex, &exists);
  }
  if (FAILED(result) || exists == FALSE)
  {
    if (collection->GetFontFamilyCount() == 0)
    {
      _outError = "the system has no fonts";
      return false;
    }
    familyIndex = 0;
    _outFamilyName = L"(the first system font family)";
  }

  ComPtr<IDWriteFontFamily> family;
  ComPtr<IDWriteFont> font;
  ComPtr<IDWriteFontFace> face;
  result = collection->GetFontFamily(familyIndex, &family);
  if (SUCCEEDED(result))
  {
    result = family->GetFirstMatchingFont(static_cast<DWRITE_FONT_WEIGHT>(_request.weight), DWRITE_FONT_STRETCH_NORMAL,
                                          DWRITE_FONT_STYLE_NORMAL, &font);
  }
  if (SUCCEEDED(result))
  {
    result = font->CreateFontFace(&face);
  }
  if (FAILED(result))
  {
    _outError = "creating the font face failed: " + HresultText(result);
    return false;
  }

  DWRITE_FONT_METRICS fontMetrics{};
  face->GetMetrics(&fontMetrics);
  const float pixelsPerDesignUnit = _request.emPixels / static_cast<float>(fontMetrics.designUnitsPerEm);

  const std::vector<UINT32> codePoints(_request.codePoints.begin(), _request.codePoints.end());
  const auto count = static_cast<UINT32>(codePoints.size());
  std::vector<UINT16> glyphIndices(codePoints.size());
  std::vector<DWRITE_GLYPH_METRICS> glyphMetrics(codePoints.size());
  result = face->GetGlyphIndices(codePoints.data(), count, glyphIndices.data());
  if (SUCCEEDED(result))
  {
    result = face->GetDesignGlyphMetrics(glyphIndices.data(), count, glyphMetrics.data(), FALSE);
  }
  if (FAILED(result))
  {
    _outError = "reading the glyphs failed: " + HresultText(result);
    return false;
  }

  std::vector<GlyphImage> images;
  std::vector<std::size_t> present; // indices into codePoints of the characters the font has
  for (std::size_t index = 0; index < codePoints.size(); ++index)
  {
    if (glyphIndices[index] == 0)
    {
      continue; // glyph 0 is the font's "missing" box: leave the character out, and the layout draws '?'
    }
    GlyphImage& image = images.emplace_back();
    image.codePoint = codePoints[index];
    image.advancePixels = static_cast<float>(glyphMetrics[index].advanceWidth) * pixelsPerDesignUnit;
    present.push_back(index);

    // One glyph at a time, its pen at the origin: the bounds are then the offset from the pen.
    const FLOAT advance = 0.0f;
    const DWRITE_GLYPH_OFFSET offset{};
    DWRITE_GLYPH_RUN run{};
    run.fontFace = face.Get();
    run.fontEmSize = _request.emPixels;
    run.glyphCount = 1;
    run.glyphIndices = &glyphIndices[index];
    run.glyphAdvances = &advance;
    run.glyphOffsets = &offset;
    ComPtr<IDWriteGlyphRunAnalysis> analysis;
    result = m_factory->CreateGlyphRunAnalysis(&run, nullptr, DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, DWRITE_MEASURING_MODE_NATURAL,
                                               DWRITE_GRID_FIT_MODE_DEFAULT, DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE, 0.0f, 0.0f, &analysis);
    RECT bounds{};
    if (SUCCEEDED(result))
    {
      // With grayscale antialiasing, the 1x1 texture holds one byte of coverage per pixel.
      result = analysis->GetAlphaTextureBounds(DWRITE_TEXTURE_ALIASED_1x1, &bounds);
    }
    if (FAILED(result))
    {
      _outError = "rasterizing a glyph failed: " + HresultText(result);
      return false;
    }
    if (bounds.right <= bounds.left || bounds.bottom <= bounds.top)
    {
      continue; // nothing to draw, such as a space
    }
    image.widthPixels = bounds.right - bounds.left;
    image.heightPixels = bounds.bottom - bounds.top;
    image.offsetPixels = {bounds.left, bounds.top};
    image.coverage.resize(static_cast<std::size_t>(image.widthPixels) * static_cast<std::size_t>(image.heightPixels));
    result =
      analysis->CreateAlphaTexture(DWRITE_TEXTURE_ALIASED_1x1, &bounds, image.coverage.data(), static_cast<UINT32>(image.coverage.size()));
    if (FAILED(result))
    {
      _outError = "rasterizing a glyph failed: " + HresultText(result);
      return false;
    }
  }

  // The font's kerning pairs among these characters, where it has any.
  std::vector<KerningPair> kerning;
  ComPtr<IDWriteFontFace1> kerningFace;
  if (SUCCEEDED(face.As(&kerningFace)) && kerningFace->HasKerningPairs() != FALSE)
  {
    for (const std::size_t left : present)
    {
      for (const std::size_t right : present)
      {
        const std::array<UINT16, 2> pair{glyphIndices[left], glyphIndices[right]};
        std::array<INT32, 2> adjustments{};
        if (SUCCEEDED(kerningFace->GetKerningPairAdjustments(2, pair.data(), adjustments.data())) && adjustments[0] != 0)
        {
          kerning.push_back({codePoints[left], codePoints[right], static_cast<float>(adjustments[0]) * pixelsPerDesignUnit});
        }
      }
    }
  }

  _outAtlas = GlyphAtlas::Pack(images, std::move(kerning));
  return true;
}

} // namespace Neuron
