// Which frame of a tag shows after a given time. Frame durations come from the art, in whole milliseconds.
#pragma once

#include "SpriteSheet.h"

#include <cstdint>

namespace Engine
{

enum class PlayMode : std::uint8_t
{
  Loop, // wraps back to the tag's first frame
  Hold  // stops on the tag's last frame
};

struct AnimationPosition
{
  std::uint32_t frameIndex = 0; // into SpriteSheet::Frames()
  bool finished = false;        // Hold only: the last frame's time has run out
};

/// The summed duration of a tag's frames.
[[nodiscard]] std::uint64_t TagDurationMs(const SpriteSheet& _sheet, const SpriteTag& _tag) noexcept;

/// The frame showing _elapsedMs after the tag started. Tags play forward; the art has no other direction (ADR-001).
[[nodiscard]] AnimationPosition FrameAt(const SpriteSheet& _sheet, const SpriteTag& _tag, std::uint64_t _elapsedMs,
                                        PlayMode _mode) noexcept;

} // namespace Engine
