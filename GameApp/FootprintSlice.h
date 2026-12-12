// How a station's footprint slice anchors its sprite on the tile it stands on (Design/MVP-Flight.md §5). Art, so client side:
// the server knows a station by its placement alone.
#pragma once

#include "IsoProjection.h"
#include "SpriteSheet.h"

#include <optional>

namespace Game
{

/// A footprint slice read: its size in tiles and the canvas pixel of its top corner.
struct FootprintSlice
{
  int sizeXTiles = 0;
  int sizeYTiles = 0;
  Neuron::PixelPoint topCornerPixels;
};

/// Reads `Footprint_<a>x<b>` from a sheet. Its rectangle is 16(a + b) x 8(a + b) px with the top corner 16b px in from
/// its left edge. Nothing if the sheet has no footprint, or the slice's name and size disagree.
[[nodiscard]] std::optional<FootprintSlice> ReadFootprint(const Neuron::SpriteSheet& _sheet);

} // namespace Game
