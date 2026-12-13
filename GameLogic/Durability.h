// A ship's shield and hull, and what a blow does to them (Design/MVP-Combat.md §3).
#pragma once

#include "FlightProtocol.h"

#include <cstdint>

namespace Game
{

/// Shield first, then hull. The shield recharges once SHIELD_RECHARGE_DELAY_TICKS have passed without a blow; the hull
/// does not. At zero hull the ship is destroyed.
class Durability
{
public:
  Durability(float _fullHull, float _fullShield) noexcept;

  /// _amount comes off the shield; what the shield can't take comes off the hull. Restarts the recharge delay, even for
  /// a blow of nothing. Shield when the shield took all of it, Hull when any reached the hull.
  HitKind TakeDamage(float _amount) noexcept;

  /// One tick: the shield recharges at _rechargePerSecond once the delay since the last blow has passed.
  void Tick(float _rechargePerSecond) noexcept;

  /// Sets hull and shield to what was kept for a ship that left and came back, each held between 0 and full. The recharge
  /// delay counts as passed, as for a ship that has just arrived.
  void Restore(float _hull, float _shield) noexcept;

  [[nodiscard]] bool IsDestroyed() const noexcept
  {
    return m_hull <= 0.0f;
  }

  [[nodiscard]] float Hull() const noexcept
  {
    return m_hull;
  }

  [[nodiscard]] float Shield() const noexcept
  {
    return m_shield;
  }

  /// Of the full hull, rounded down, but 1 while any hull is left, so a living ship never reads as dead.
  [[nodiscard]] std::uint8_t HullPercent() const noexcept;
  /// Of the full shield, rounded down; 0 for a ship that has none.
  [[nodiscard]] std::uint8_t ShieldPercent() const noexcept;

private:
  float m_fullHull = 0.0f;
  float m_fullShield = 0.0f;
  float m_hull = 0.0f;
  float m_shield = 0.0f;
  int m_ticksSinceBlow = 0;
};

} // namespace Game
