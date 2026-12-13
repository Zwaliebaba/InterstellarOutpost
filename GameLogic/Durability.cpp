#include "pch.h"

#include "Durability.h"

#include "CombatTuning.h"
#include "FlightTuning.h"

namespace Game
{

namespace
{

[[nodiscard]] std::uint8_t Percent(float _value, float _full) noexcept
{
  if (_full <= 0.0f || _value <= 0.0f)
  {
    return 0;
  }
  return static_cast<std::uint8_t>(std::clamp(std::floor(_value / _full * 100.0f), 1.0f, 100.0f));
}

} // namespace

Durability::Durability(float _fullHull, float _fullShield) noexcept
  : m_fullHull(_fullHull),
    m_fullShield(_fullShield),
    m_hull(_fullHull),
    m_shield(_fullShield),
    m_ticksSinceBlow(SHIELD_RECHARGE_DELAY_TICKS)
{
}

HitKind Durability::TakeDamage(float _amount) noexcept
{
  m_ticksSinceBlow = 0;
  const float absorbed = std::min(m_shield, std::max(0.0f, _amount));
  m_shield -= absorbed;
  const float through = std::max(0.0f, _amount) - absorbed;
  if (through <= 0.0f)
  {
    return HitKind::Shield;
  }
  m_hull = std::max(0.0f, m_hull - through);
  return HitKind::Hull;
}

void Durability::Tick(float _rechargePerSecond) noexcept
{
  if (m_ticksSinceBlow < SHIELD_RECHARGE_DELAY_TICKS)
  {
    ++m_ticksSinceBlow;
    return;
  }
  m_shield = std::min(m_fullShield, m_shield + _rechargePerSecond * TICK_SECONDS);
}

void Durability::Restore(float _hull, float _shield) noexcept
{
  m_hull = std::clamp(_hull, 0.0f, m_fullHull);
  m_shield = std::clamp(_shield, 0.0f, m_fullShield);
  m_ticksSinceBlow = SHIELD_RECHARGE_DELAY_TICKS;
}

std::uint8_t Durability::HullPercent() const noexcept
{
  return Percent(m_hull, m_fullHull);
}

std::uint8_t Durability::ShieldPercent() const noexcept
{
  return Percent(m_shield, m_fullShield);
}

} // namespace Game
