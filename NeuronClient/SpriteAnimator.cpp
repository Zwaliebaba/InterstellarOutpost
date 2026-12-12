#include "pch.h"

#include "SpriteAnimator.h"

namespace Neuron
{

std::uint64_t TagDurationMs(const SpriteSheet& _sheet, const SpriteTag& _tag) noexcept
{
  std::uint64_t totalMs = 0;
  for (std::uint32_t frame = _tag.firstFrame; frame <= _tag.lastFrame; ++frame)
  {
    totalMs += _sheet.Frames()[frame].durationMs;
  }
  return totalMs;
}

AnimationPosition FrameAt(const SpriteSheet& _sheet, const SpriteTag& _tag, std::uint64_t _elapsedMs, PlayMode _mode) noexcept
{
  const std::uint64_t totalMs = TagDurationMs(_sheet, _tag);
  if (totalMs == 0)
  {
    return {_tag.firstFrame, true};
  }
  std::uint64_t remainingMs = _elapsedMs;
  if (_mode == PlayMode::Loop)
  {
    remainingMs %= totalMs;
  }
  else if (remainingMs >= totalMs)
  {
    return {_tag.lastFrame, true};
  }
  for (std::uint32_t frame = _tag.firstFrame; frame <= _tag.lastFrame; ++frame)
  {
    const std::uint32_t durationMs = _sheet.Frames()[frame].durationMs;
    if (remainingMs < durationMs)
    {
      return {frame, false};
    }
    remainingMs -= durationMs;
  }
  return {_tag.lastFrame, _mode == PlayMode::Hold};
}

} // namespace Neuron
