#include "pch.h"

#include "ShipPrediction.h"

#include "CombatTuning.h"
#include "FlightTuning.h"

#include <utility>

namespace Game
{

ShipPrediction::ShipPrediction(const ShipFlightState& _state, int _laserCooldownTicks, SafeZones _safeZones) noexcept
  : m_safeZones(std::move(_safeZones)),
    m_state(_state),
    m_previousPositionWorld(_state.positionWorld),
    m_laserCooldownTicks(_laserCooldownTicks)
{
}

bool ShipPrediction::Step(const ShipCommand& _command, std::span<const Neuron::WorldRect> _obstaclesWorld, const RockScene& _rocks) noexcept
{
  m_previousPositionWorld = m_state.positionWorld;
  ShipFlight flight(m_state);
  flight.Step(_command.throttle, _command.turn, _obstaclesWorld, _rocks);
  m_state = flight.State();

  m_laserCooldownTicks = std::max(0, m_laserCooldownTicks - 1);
  if (!_command.fire || m_laserCooldownTicks > 0 || m_safeZones.InSafeZone(m_state.positionWorld))
  {
    return false;
  }
  m_laserCooldownTicks = LASER_COOLDOWN_TICKS;
  return true;
}

void ShipPrediction::Reconcile(const ShipFlightState& _serverState, int _serverCooldownTicks, std::span<const ShipCommand> _unapplied,
                               std::span<const Neuron::WorldRect> _obstaclesWorld, std::span<const Rock> _rocks,
                               std::uint32_t _serverTick) noexcept
{
  const Neuron::WorldVector predictedWorld = m_state.positionWorld;
  const Neuron::WorldVector previousWorld = m_previousPositionWorld;

  m_state = _serverState;
  m_laserCooldownTicks = _serverCooldownTicks;
  std::uint32_t tick = _serverTick;
  for (const ShipCommand& command : _unapplied)
  {
    static_cast<void>(Step(command, _obstaclesWorld, {_rocks, ++tick}));
  }

  // The ship is drawn between the last two ticks; both move by the correction, and the offset takes it back.
  const Neuron::WorldVector correctionWorld = m_state.positionWorld - predictedWorld;
  m_previousPositionWorld = previousWorld + correctionWorld;
  if (correctionWorld.x == 0.0f && correctionWorld.y == 0.0f)
  {
    return;
  }
  m_correctionWorld = m_correctionWorld - correctionWorld;
  m_blendLeftMs = static_cast<float>(PREDICTION_BLEND_MS);
  if (Neuron::Length(m_correctionWorld) >= PREDICTION_SNAP_TILES)
  {
    m_correctionWorld = {};
    m_blendLeftMs = 0.0f;
  }
}

void ShipPrediction::Blend(std::uint64_t _deltaMs) noexcept
{
  const float deltaMs = static_cast<float>(_deltaMs);
  if (deltaMs >= m_blendLeftMs)
  {
    m_correctionWorld = {};
    m_blendLeftMs = 0.0f;
    return;
  }
  m_correctionWorld = m_correctionWorld * ((m_blendLeftMs - deltaMs) / m_blendLeftMs);
  m_blendLeftMs -= deltaMs;
}

Neuron::WorldVector ShipPrediction::DrawnPositionWorld(float _tickFraction) const noexcept
{
  return m_previousPositionWorld + (m_state.positionWorld - m_previousPositionWorld) * _tickFraction + m_correctionWorld;
}

} // namespace Game
