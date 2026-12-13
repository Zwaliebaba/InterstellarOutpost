// Draws a font's glyphs with DirectWrite into a GlyphAtlas, on the CPU (ADR-021). Windows only.
#pragma once

#include "WindowsHeaders.h"

#include "GlyphAtlas.h"

#include <dwrite_2.h>
#include <wrl/client.h>

#include <string>

namespace Neuron
{

class GlyphRasterizer
{
public:
  /// Creates the shared DirectWrite factory.
  [[nodiscard]] bool Create(std::string& _outError);

  /// Rasterizes every character of _request with grayscale antialiasing and packs them, with the font's kerning pairs
  /// between them, into _outAtlas. A family missing from the system falls back to the system's message font, and then to
  /// the collection's first family; _outFamilyName says which was used. A character the font lacks gets no glyph.
  [[nodiscard]] bool Rasterize(const FontRequest& _request, GlyphAtlas& _outAtlas, std::wstring& _outFamilyName,
                               std::string& _outError) const;

private:
  Microsoft::WRL::ComPtr<IDWriteFactory2> m_factory;
};

} // namespace Neuron
