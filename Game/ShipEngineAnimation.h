// Which frame a ship shows: idle, engine start, loop and stop, in 8 directions (Design/MVP-Flight.md §4).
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
  /// Finds Idle_D<n> and Engine_D<n>_Start|Loop|Stop for all 16 directions, and fails naming the first one missing.
  /// The sheet must outlive the animation.
  [[nodiscard]] static bool Create(const Engine::SpriteSheet& _sheet, Engine::Direction _facing, ShipEngineAnimation& _outAnimation,
                                   std::string& _outError);

  /// Advances by _deltaMs of render time, given the ship's facing and whether it is thrusting.
  void Update(Engine::Direction _facing, bool _thrusting, std::uint64_t _deltaMs) noexcept;

  [[nodiscard]] EnginePhase Phase() const noexcept
  {
    return m_phase;
  }
  [[nodiscard]] Engine::Direction Facing() const noexcept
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
    Engine::SpriteTag idle;
    Engine::SpriteTag start;
    Engine::SpriteTag loop;
    Engine::SpriteTag stop;
    std::uint64_t startMs = 0;
    std::uint64_t loopMs = 0;
    std::uint64_t stopMs = 0;
  };

  void Enter(EnginePhase _phase) noexcept;
  [[nodiscard]] const DirectionTags& Tags() const noexcept
  {
    return m_tags[static_cast<std::size_t>(Engine::DirectionIndex(m_facing))];
  }

  const Engine::SpriteSheet* m_sheet = nullptr;
  std::array<DirectionTags, Engine::DIRECTION_COUNT> m_tags;
  EnginePhase m_phase = EnginePhase::Idle;
  Engine::Direction m_facing = Engine::Direction::D1;
  std::uint64_t m_elapsedMs = 0;
};

} // namespace Game
