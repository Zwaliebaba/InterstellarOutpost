#include "pch.h"

#include "ShipEffects.h"

#include "CombatTuning.h"

namespace Game
{

DamageStage DamageStageFor(std::uint8_t _hullPercent) noexcept
{
  if (_hullPercent <= DAMAGE_HEAVY_PERCENT)
  {
    return DamageStage::Heavy;
  }
  return _hullPercent <= DAMAGE_LIGHT_PERCENT ? DamageStage::Light : DamageStage::None;
}

std::string_view EffectSizeName(ShipClass _shipClass) noexcept
{
  return _shipClass == ShipClass::Destroyer ? "Medium" : "Small";
}

std::string_view DebrisTagFor(EntityId _shipId) noexcept
{
  return DEBRIS_TAGS[_shipId % DEBRIS_TAGS.size()];
}

Neuron::WorldVector DriftPositionWorld(Neuron::WorldVector _originWorld, Neuron::WorldVector _velocityTilesPerSecond,
                                       std::uint64_t _elapsedMs) noexcept
{
  return _originWorld + _velocityTilesPerSecond * (static_cast<float>(_elapsedMs) / 1000.0f);
}

} // namespace Game
