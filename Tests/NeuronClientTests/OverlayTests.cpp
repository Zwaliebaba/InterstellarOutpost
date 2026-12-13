#include "pch.h"

#include "GlyphAtlas.h"
#include "OverlayBatch.h"

#include <algorithm>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronClientTests
{

namespace
{

constexpr std::uint32_t ART_SLOT = 3;
constexpr std::uint32_t FONT_SLOT = 4;

/// A glyph image of one coverage value throughout.
Neuron::GlyphImage FilledGlyph(char32_t _codePoint, int _widthPixels, int _heightPixels, Neuron::PixelPoint _offsetPixels,
                               float _advancePixels, std::uint8_t _coverage = 0xFF)
{
  Neuron::GlyphImage image;
  image.codePoint = _codePoint;
  image.widthPixels = _widthPixels;
  image.heightPixels = _heightPixels;
  image.offsetPixels = _offsetPixels;
  image.advancePixels = _advancePixels;
  image.coverage.assign(static_cast<std::size_t>(_widthPixels) * static_cast<std::size_t>(_heightPixels), _coverage);
  return image;
}

/// A small font: 'A' 5 x 7 advancing 6.4, 'V' 5 x 7 advancing 6.4 and kerned 1.5 closer after an A, '?' 4 x 7, and a space
/// with nothing to draw.
Neuron::GlyphAtlas TestAtlas()
{
  const std::vector<Neuron::GlyphImage> images{FilledGlyph(U'A', 5, 7, {0, -7}, 6.4f), FilledGlyph(U'V', 5, 7, {1, -7}, 6.4f, 0x80),
                                               FilledGlyph(U'?', 4, 7, {0, -7}, 5.0f), FilledGlyph(U' ', 0, 0, {}, 3.0f)};
  return Neuron::GlyphAtlas::Pack(images, {{U'A', U'V', -1.5f}});
}

bool Covers(const Neuron::OverlayInstance& _instance, int _x, int _y) noexcept
{
  return _x >= _instance.xPixels && _x < _instance.xPixels + static_cast<int>(_instance.widthPixels) && _y >= _instance.yPixels &&
         _y < _instance.yPixels + static_cast<int>(_instance.heightPixels);
}

} // namespace

TEST_CLASS(OverlayBatchTests)
{
public:
  TEST_METHOD(ArtIsDrawnAtTheWholeNumberScale)
  {
    Neuron::OverlayBatch batch(3);
    batch.AddArt({ART_SLOT, {10, 20, 4, 5}, {}}, {100, 50}, 2);
    Assert::AreEqual(std::size_t{1}, batch.Instances().size());
    const Neuron::OverlayInstance& instance = batch.Instances().front();
    Assert::AreEqual(100, instance.xPixels);
    Assert::AreEqual(50, instance.yPixels);
    Assert::AreEqual(12u, instance.widthPixels);
    Assert::AreEqual(15u, instance.heightPixels);
    Assert::AreEqual(10u, instance.texelX);
    Assert::AreEqual(4u, instance.texelWidth);
    Assert::AreEqual(ART_SLOT, instance.textureSlot);
    Assert::AreEqual(Neuron::UNTINTED_BGRA, instance.colorBgra);
    Assert::AreEqual(2u, instance.rampIndex);
  }

  TEST_METHOD(AScaleBelowOneIsHeldAtOne)
  {
    Assert::AreEqual(1, Neuron::OverlayBatch(0).Scale());
  }

  TEST_METHOD(ANineSliceCoversItsRectangleExactlyOnce)
  {
    // A 7 x 7 piece whose middle texel stretches: corners of 3 x 3 texels, at scale 2.
    Neuron::OverlayBatch batch(2);
    const Neuron::PixelRect target{40, 30, 100, 64};
    batch.AddNineSlice({ART_SLOT, {0, 0, 7, 7}, {3, 3, 1, 1}}, target);
    Assert::AreEqual(std::size_t{9}, batch.Instances().size());
    for (int y = target.y - 1; y <= target.y + target.height; ++y)
    {
      for (int x = target.x - 1; x <= target.x + target.width; ++x)
      {
        const auto covering =
          std::ranges::count_if(batch.Instances(), [x, y](const Neuron::OverlayInstance& _instance) { return Covers(_instance, x, y); });
        const bool inside = x >= target.x && x < target.x + target.width && y >= target.y && y < target.y + target.height;
        Assert::AreEqual(inside ? 1 : 0, static_cast<int>(covering));
      }
    }
    // The corners keep their own size; the middle reads the one texel that stretches.
    const Neuron::OverlayInstance& topLeft = batch.Instances()[0];
    Assert::AreEqual(6u, topLeft.widthPixels);
    Assert::AreEqual(3u, topLeft.texelWidth);
    const Neuron::OverlayInstance& middle = batch.Instances()[4];
    Assert::AreEqual(3u, middle.texelX);
    Assert::AreEqual(1u, middle.texelWidth);
    Assert::AreEqual(88u, middle.widthPixels);
  }

  TEST_METHOD(ANineSliceSmallerThanItsCornersDoesNotOverlap)
  {
    Neuron::OverlayBatch batch(3);
    const Neuron::PixelRect target{0, 0, 10, 10};
    batch.AddNineSlice({ART_SLOT, {0, 0, 7, 7}, {3, 3, 1, 1}}, target);
    for (int y = 0; y < 10; ++y)
    {
      for (int x = 0; x < 10; ++x)
      {
        Assert::AreEqual(1, static_cast<int>(std::ranges::count_if(batch.Instances(), [x, y](const Neuron::OverlayInstance& _instance)
                                                                   { return Covers(_instance, x, y); })));
      }
    }
  }

  TEST_METHOD(AStretchedStripReadsItsTexelsOverTheWholeRectangle)
  {
    Neuron::OverlayBatch batch(3);
    batch.AddStretched({ART_SLOT, {8, 0, 1, 16}, {}}, {0, 0, 1921, 48});
    const Neuron::OverlayInstance& instance = batch.Instances().front();
    Assert::AreEqual(1921u, instance.widthPixels);
    Assert::AreEqual(1u, instance.texelWidth);
    Assert::AreEqual(16u, instance.texelHeight);
  }

  TEST_METHOD(EmptyRectanglesDrawNothing)
  {
    Neuron::OverlayBatch batch(2);
    batch.AddSolid({0, 0, 0, 5}, 0xFF000000u);
    batch.AddStretched({ART_SLOT, {0, 0, 1, 3}, {}}, {0, 0, 0, 6});
    Assert::IsTrue(batch.Instances().empty());
    batch.AddSolid({1, 2, 3, 4}, 0xFF000000u);
    Assert::AreEqual(Neuron::SOLID_COLOR_SLOT, batch.Instances().front().textureSlot);
    Assert::AreEqual(0xFF000000u, batch.Instances().front().colorBgra);
  }

  TEST_METHOD(TextIsPlacedFromItsBaselineAndTinted)
  {
    const Neuron::GlyphAtlas atlas = TestAtlas();
    Neuron::OverlayBatch batch(3);
    const int advance = batch.AddText(atlas, FONT_SLOT, "A V", {100, 200}, 0xFFFFFFFFu);
    // The space has nothing to draw: two glyphs, at the pen rounded to a whole pixel.
    Assert::AreEqual(std::size_t{2}, batch.Instances().size());
    Assert::AreEqual(100, batch.Instances()[0].xPixels);
    Assert::AreEqual(193, batch.Instances()[0].yPixels);
    Assert::AreEqual(110, batch.Instances()[1].xPixels); // 6.4 + 3.0 = 9.4 rounds to 9, then V's offset of 1
    Assert::AreEqual(5u, batch.Instances()[1].widthPixels);
    Assert::AreEqual(FONT_SLOT, batch.Instances()[1].textureSlot);
    Assert::AreEqual(0xFFFFFFFFu, batch.Instances()[1].colorBgra);
    Assert::AreEqual(16, advance); // 6.4 + 3.0 + 6.4 = 15.8
  }
};

TEST_CLASS(GlyphAtlasTests)
{
public:
  TEST_METHOD(PackedGlyphsDoNotOverlapAndKeepAGap)
  {
    std::vector<Neuron::GlyphImage> images;
    for (char32_t codePoint = U'A'; codePoint <= U'Z'; ++codePoint)
    {
      const int size = 3 + static_cast<int>(codePoint % 7);
      images.push_back(FilledGlyph(codePoint, size, size + 2, {0, -size}, 8.0f));
    }
    const Neuron::GlyphAtlas atlas = Neuron::GlyphAtlas::Pack(images, {});
    for (char32_t a = U'A'; a <= U'Z'; ++a)
    {
      const Neuron::Glyph* first = atlas.Find(a);
      Assert::IsNotNull(first);
      const Neuron::PixelRect& rect = first->texelRect;
      Assert::IsTrue(rect.x >= 0 && rect.y >= 0 && rect.x + rect.width <= atlas.WidthPixels() &&
                     rect.y + rect.height <= atlas.HeightPixels());
      for (char32_t b = a + 1; b <= U'Z'; ++b)
      {
        const Neuron::PixelRect& other = atlas.Find(b)->texelRect;
        const Neuron::PixelRect grown{other.x - Neuron::GlyphAtlas::GLYPH_GAP_PIXELS, other.y - Neuron::GlyphAtlas::GLYPH_GAP_PIXELS,
                                      other.width + 2 * Neuron::GlyphAtlas::GLYPH_GAP_PIXELS,
                                      other.height + 2 * Neuron::GlyphAtlas::GLYPH_GAP_PIXELS};
        Assert::IsFalse(Neuron::Overlaps(rect, grown));
      }
    }
  }

  TEST_METHOD(TexelsAreWhiteWithTheCoverageAsAlpha)
  {
    const Neuron::GlyphAtlas atlas = TestAtlas();
    Assert::AreEqual(static_cast<std::size_t>(atlas.WidthPixels()) * static_cast<std::size_t>(atlas.HeightPixels()) * 4,
                     atlas.Pixels().size());
    const Neuron::PixelRect& v = atlas.Find(U'V')->texelRect;
    const std::size_t texel =
      (static_cast<std::size_t>(v.y) * static_cast<std::size_t>(atlas.WidthPixels()) + static_cast<std::size_t>(v.x)) * 4;
    Assert::AreEqual(0xFF, static_cast<int>(atlas.Pixels()[texel]));
    Assert::AreEqual(0xFF, static_cast<int>(atlas.Pixels()[texel + 2]));
    Assert::AreEqual(0x80, static_cast<int>(atlas.Pixels()[texel + 3]));
  }

  TEST_METHOD(AGlyphWithNothingToDrawKeepsItsAdvance)
  {
    const Neuron::GlyphAtlas atlas = TestAtlas();
    const Neuron::Glyph* space = atlas.Find(U' ');
    Assert::IsNotNull(space);
    Assert::AreEqual(0, space->texelRect.width);
    Assert::AreEqual(3, atlas.AdvancePixels(" "));
  }

  TEST_METHOD(KerningMovesTheNextGlyph)
  {
    const Neuron::GlyphAtlas atlas = TestAtlas();
    const std::vector<Neuron::PlacedGlyph> placed = atlas.Layout("AV");
    Assert::AreEqual(std::size_t{2}, placed.size());
    Assert::AreEqual(0, placed[0].topLeftPixels.x);
    Assert::AreEqual(-7, placed[0].topLeftPixels.y);
    Assert::AreEqual(5 + 1, placed[1].topLeftPixels.x); // 6.4 - 1.5 = 4.9 rounds to 5, then V's offset of 1
    Assert::AreEqual(11, atlas.AdvancePixels("AV"));    // 4.9 + 6.4 = 11.3
    Assert::AreEqual(-1.5f, atlas.KerningPixels(U'A', U'V'), 0.0f);
    Assert::AreEqual(0.0f, atlas.KerningPixels(U'V', U'A'), 0.0f);
  }

  TEST_METHOD(AMissingCharacterIsDrawnAsAQuestionMark)
  {
    const Neuron::GlyphAtlas atlas = TestAtlas();
    const std::vector<Neuron::PlacedGlyph> placed = atlas.Layout("A\xC3\xA9");
    Assert::AreEqual(std::size_t{2}, placed.size());
    Assert::IsTrue(placed[1].glyph->codePoint == U'?');
  }

  TEST_METHOD(AnEmptyAtlasIsOneTransparentTexel)
  {
    const Neuron::GlyphAtlas atlas = Neuron::GlyphAtlas::Pack({}, {});
    Assert::AreEqual(1, atlas.WidthPixels());
    Assert::AreEqual(1, atlas.HeightPixels());
    Assert::AreEqual(0, static_cast<int>(atlas.Pixels()[3]));
    Assert::IsTrue(atlas.Layout("A").empty());
  }
};

TEST_CLASS(DecodeUtf8Tests)
{
public:
  TEST_METHOD(DecodesOneToFourByteSequences)
  {
    Assert::IsTrue(Neuron::DecodeUtf8("A\xC2\xB1\xE2\x80\x94\xF0\x9F\x9A\x80") == std::u32string{U'A', 0xB1, 0x2014, 0x1F680});
  }

  TEST_METHOD(MalformedBytesBecomeReplacementCharacters)
  {
    // A stray continuation byte, a truncated sequence at the end, and an overlong encoding of '/'.
    Assert::IsTrue(Neuron::DecodeUtf8("\x80"
                                      "A\xC2") == std::u32string{0xFFFD, U'A', 0xFFFD});
    Assert::IsTrue(Neuron::DecodeUtf8("\xC0\xAF") == std::u32string{0xFFFD, 0xFFFD});
  }
};

} // namespace NeuronClientTests
