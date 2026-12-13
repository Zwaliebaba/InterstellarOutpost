// What the client draws of the asteroid belt (Design/MVP-Mining.md §3; ADR-023): each rock where its entry puts it at the
// tick drawn, by size, and a puff of dust where a rock shrank or went.
#pragma once

#include "AsteroidBelt.h"
#include "FlightProtocol.h"
#include "IsoProjection.h"
#include "SpriteSheet.h"

#include <array>
#include <span>
#include <string_view>
#include <vector>

namespace Game
{

/// The sprite each size of rock is drawn with, in RockSize order. One frame each, drawn as it is: no ramp is swapped on a rock.
inline constexpr std::array<std::string_view, 3> ROCK_SPRITE_PATHS = {"Environment/Asteroid-Large", "Environment/Asteroid-Medium",
                                                                      "Environment/Asteroid-Small"};

/// The puff where a rock shrank or went: Effect-MiningSpark's cutting loop, played once.
inline constexpr std::string_view ROCK_PUFF_SPRITE_PATH = "Effects/Effect-MiningSpark";
inline constexpr std::string_view ROCK_PUFF_TAG = "Mine_Loop";

[[nodiscard]] std::string_view RockSpritePath(RockSize _size) noexcept;

/// The point of a rock sprite's canvas that sits on the rock's position: the middle of its first frame's opaque pixels,
/// which is where the center of the rock it shows projects. The middle of the canvas for a sheet with nothing drawn.
[[nodiscard]] Neuron::PixelPoint RockAnchorPixels(const Neuron::SpriteSheet& _sheet) noexcept;

/// A rock as it is drawn at one moment.
struct DrawnRock
{
  RockId id = 0;
  RockSize size = RockSize::Large;
  Neuron::WorldVector positionWorld;
  Neuron::WorldRect footprintWorld; // the square round its collision circle: what the draw order sorts it by
};

/// The belt as the client draws it. It keeps the rocks from the snapshots' records, as FlightClient does, so that it still
/// knows where a rock was when the record that it went arrives.
class RockView
{
public:
  /// Applies _snapshot's rock records. Each rock that changed size or went starts a puff where it is at _tick.
  void Apply(const SectorSnapshot& _snapshot, double _tick);

  /// Every rock at _tick, which may fall between two ticks, in the order they entered.
  [[nodiscard]] std::vector<DrawnRock> RocksAt(double _tick) const;

  /// Where each puff started since the last call is, oldest first.
  [[nodiscard]] std::vector<Neuron::WorldVector> TakePuffs();

  /// The rocks as the records so far have them.
  [[nodiscard]] std::span<const Rock> Rocks() const noexcept
  {
    return m_rocks;
  }

private:
  std::vector<Rock> m_rocks;
  std::vector<Neuron::WorldVector> m_puffsWorld;
};

} // namespace Game
