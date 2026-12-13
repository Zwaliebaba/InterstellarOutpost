#include "pch.h"

#include "StationState.h"

#include <algorithm>

namespace Game
{

StationStage StationStageFor(int _integrityPercent) noexcept
{
  const int percent = std::clamp(_integrityPercent, 0, 100);
  if (percent == 100)
  {
    return StationStage::Intact;
  }
  if (percent == 0)
  {
    return StationStage::Destroyed;
  }
  // 80 to 99 is the first stage, 1 to 19 the fifth.
  return static_cast<StationStage>(static_cast<int>(StationStage::Damaged1) + (99 - percent) / 20);
}

std::string_view StationStateTag(StationState _state) noexcept
{
  switch (_state.stage)
  {
  case StationStage::Intact:
    return _state.powered ? "On" : "Dark";
  case StationStage::Damaged1:
    return "Damaged1";
  case StationStage::Damaged2:
    return "Damaged2";
  case StationStage::Damaged3:
    return "Damaged3";
  case StationStage::Damaged4:
    return "Damaged4";
  case StationStage::Damaged5:
    return "Damaged5";
  case StationStage::Destroyed:
    return "Destroyed";
  }
  return "On";
}

std::array<BreachOverlay, STATION_BREACH_COUNT> BreachOverlays(StationStage _stage, bool _smouldering) noexcept
{
  using enum BreachOverlay;
  switch (_stage)
  {
  case StationStage::Damaged2:
    return {Light, None, None, None, None};
  case StationStage::Damaged3:
    return {Light, Light, None, None, None};
  case StationStage::Damaged4:
    return {Heavy, Light, Light, None, None};
  case StationStage::Damaged5:
    return {Heavy, Heavy, Heavy, Light, Light};
  case StationStage::Destroyed:
    return _smouldering ? std::array{Light, Light, Light, None, None} : std::array{None, None, None, None, None};
  default:
    return {None, None, None, None, None};
  }
}

std::size_t NewestBreach(StationStage _stage) noexcept
{
  switch (_stage)
  {
  case StationStage::Damaged3:
    return 1;
  case StationStage::Damaged4:
    return 2;
  case StationStage::Damaged5:
    return 4;
  default:
    return 0;
  }
}

} // namespace Game
