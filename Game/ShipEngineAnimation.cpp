#include "pch.h"

#include "ShipEngineAnimation.h"

#include "SpriteAnimator.h"

namespace Game
{

namespace
{

bool FindTag(const Engine::SpriteSheet& _sheet, const std::string& _name, Engine::SpriteTag& _outTag, std::string& _outError)
{
  const Engine::SpriteTag* tag = _sheet.FindTag(_name);
  if (tag == nullptr)
  {
    _outError = "the ship has no tag " + _name;
    return false;
  }
  _outTag = *tag;
  return true;
}

} // namespace

bool ShipEngineAnimation::Create(const Engine::SpriteSheet& _sheet, Engine::Direction _facing, ShipEngineAnimation& _outAnimation,
                                 std::string& _outError)
{
  _outAnimation = ShipEngineAnimation{};
  _outAnimation.m_sheet = &_sheet;
  _outAnimation.m_facing = _facing;
  for (int index = 0; index < Engine::DIRECTION_COUNT; ++index)
  {
    const Engine::Direction direction = Engine::DirectionFromIndex(index);
    DirectionTags& tags = _outAnimation.m_tags[static_cast<std::size_t>(index)];
    if (!FindTag(_sheet, Engine::DirectionName("Idle", direction), tags.idle, _outError) ||
        !FindTag(_sheet, Engine::DirectionName("Engine", direction, "Start"), tags.start, _outError) ||
        !FindTag(_sheet, Engine::DirectionName("Engine", direction, "Loop"), tags.loop, _outError) ||
        !FindTag(_sheet, Engine::DirectionName("Engine", direction, "Stop"), tags.stop, _outError))
    {
      return false;
    }
    tags.startMs = Engine::TagDurationMs(_sheet, tags.start);
    tags.loopMs = Engine::TagDurationMs(_sheet, tags.loop);
    tags.stopMs = Engine::TagDurationMs(_sheet, tags.stop);
  }
  return true;
}

void ShipEngineAnimation::Enter(EnginePhase _phase) noexcept
{
  m_phase = _phase;
  m_elapsedMs = 0;
}

void ShipEngineAnimation::Update(Engine::Direction _facing, bool _thrusting, std::uint64_t _deltaMs) noexcept
{
  if (_facing != m_facing)
  {
    m_facing = _facing;
    if (m_phase == EnginePhase::Start || m_phase == EnginePhase::Loop)
    {
      // Running: carry on in the new direction's loop. Restarting Start on every turn step would never reach the loop.
      m_phase = EnginePhase::Loop;
      m_elapsedMs = Tags().loopMs == 0 ? 0 : m_elapsedMs % Tags().loopMs;
    }
    else
    {
      Enter(_thrusting ? EnginePhase::Start : EnginePhase::Idle);
    }
  }

  switch (m_phase)
  {
  case EnginePhase::Idle:
    if (_thrusting)
    {
      Enter(EnginePhase::Start);
    }
    break;
  case EnginePhase::Start:
  case EnginePhase::Loop:
    if (!_thrusting)
    {
      Enter(EnginePhase::Stop);
    }
    break;
  case EnginePhase::Stop:
    if (_thrusting)
    {
      Enter(EnginePhase::Start);
    }
    break;
  }

  m_elapsedMs += _deltaMs;
  if (m_phase == EnginePhase::Start && m_elapsedMs >= Tags().startMs)
  {
    m_phase = EnginePhase::Loop;
    m_elapsedMs -= Tags().startMs;
  }
  else if (m_phase == EnginePhase::Stop && m_elapsedMs >= Tags().stopMs)
  {
    Enter(EnginePhase::Idle);
  }
}

std::uint32_t ShipEngineAnimation::FrameIndex() const noexcept
{
  const DirectionTags& tags = Tags();
  switch (m_phase)
  {
  case EnginePhase::Start:
    return Engine::FrameAt(*m_sheet, tags.start, m_elapsedMs, Engine::PlayMode::Hold).frameIndex;
  case EnginePhase::Loop:
    return Engine::FrameAt(*m_sheet, tags.loop, m_elapsedMs, Engine::PlayMode::Loop).frameIndex;
  case EnginePhase::Stop:
    return Engine::FrameAt(*m_sheet, tags.stop, m_elapsedMs, Engine::PlayMode::Hold).frameIndex;
  case EnginePhase::Idle:
    break;
  }
  return tags.idle.firstFrame; // Idle is a still: its one frame is held, whatever its duration
}

} // namespace Game
