// Which frame a ship shows: idle, engine start, loop and stop, in 64 directions (Design/MVP-Flight.md §4).
// It knows tags and milliseconds, and nothing about drawing.
#pragma once

#include "Direction.h"
#include "SpriteSheet.h"

#include <array>
#include <cstdint>
#include <string>

namespace Game
{

enum class EnginePhase : std::uint8_t
{
  Idle,
  Start,
  Loop,
  Stop
};

class ShipEngineAnimation
{
public:
  /// Finds Idle_D<n> and Engine_D<n>_Start|Loop|Stop for all 64 directions, and fails naming the first one missing.
  /// The sheet must outlive the animation.
  [[nodiscard]] static bool Create(const Neuron::SpriteSheet& _sheet, Neuron::Direction _facing, ShipEngineAnimation& _outAnimation,
                                   std::string& _outError);

  /// Advances by _deltaMs of render time, given the ship's facing and whether it is thrusting.
  void Update(Neuron::Direction _facing, bool _thrusting, std::uint64_t _deltaMs) noexcept;

  [[nodiscard]] EnginePhase Phase() const noexcept
  {
    return m_phase;
  }
  [[nodiscard]] Neuron::Direction Facing() const noexcept
  {
    return m_facing;
  }
  [[nodiscard]] std::uint64_t PhaseElapsedMs() const noexcept
  {
    return m_elapsedMs;
  }

  /// The frame to draw, an index into the sheet's frames.
  [[nodiscard]] std::uint32_t FrameIndex() const noexcept;

private:
  struct DirectionTags
  {
    Neuron::SpriteTag idle;
    Neuron::SpriteTag start;
    Neuron::SpriteTag loop;
    Neuron::SpriteTag stop;
    std::uint64_t startMs = 0;
    std::uint64_t loopMs = 0;
    std::uint64_t stopMs = 0;
  };

  void Enter(EnginePhase _phase) noexcept;
  [[nodiscard]] const DirectionTags& Tags() const noexcept
  {
    return m_tags[static_cast<std::size_t>(Neuron::DirectionIndex(m_facing))];
  }

  const Neuron::SpriteSheet* m_sheet = nullptr;
  std::array<DirectionTags, Neuron::DIRECTION_COUNT> m_tags;
  EnginePhase m_phase = EnginePhase::Idle;
  Neuron::Direction m_facing = Neuron::Direction::D1;
  std::uint64_t m_elapsedMs = 0;
};

} // namespace Game
