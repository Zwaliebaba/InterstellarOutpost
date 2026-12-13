// The own ship, flown ahead of the server by the commands it has not applied yet (Design/MVP-Combat.md §5, ADR-013).
#pragma once

#include "FlightProtocol.h"
#include "RockBlocking.h"
#include "SafeZones.h"
#include "ShipFlight.h"

#include <cstdint>
#include <span>

namespace Game
{

/// The server tick that applies command _sequence, if the server goes on applying one a tick after the snapshot of
/// _snapshotTick, which had applied _lastAppliedSequence. The tick the own ship is predicted at, and so the rocks it flies
/// among (ADR-023). A late or early command makes it a tick or two out, which the next snapshot corrects.
[[nodiscard]] constexpr std::uint32_t PredictedServerTick(std::uint32_t _snapshotTick, std::uint32_t _lastAppliedSequence,
                                                          std::uint32_t _sequence) noexcept
{
  return _snapshotTick + (_sequence - _lastAppliedSequence);
}

/// Flies the own ship on the client exactly as the server flies it, one command a tick, and takes the server's word for
/// it whenever a snapshot arrives. What the server corrects is not shown as a jump: the drawn ship keeps where it was and
/// the difference is blended away, unless it is PREDICTION_SNAP_TILES or more.
class ShipPrediction
{
public:
  /// A ship with no history: _state, its gun _laserCooldownTicks from ready, and nothing to blend. Its gun holds fire inside
  /// _safeZones, the sector's, which the server holds it by too (ADR-034); the default has none.
  ShipPrediction(const ShipFlightState& _state, int _laserCooldownTicks, SafeZones _safeZones = {}) noexcept;

  /// One tick of _command, as the server's Fly runs it: fly among _rocks where they are on the server tick that will apply
  /// it, then count the gun down, then fire if the trigger is held, the gun is ready and the ship is not in a safe zone. True
  /// when it fires.
  bool Step(const ShipCommand& _command, std::span<const Neuron::WorldRect> _obstaclesWorld, const RockScene& _rocks = {}) noexcept;

  /// Takes the server's state and gun as of the last command it applied, on _serverTick, and flies _unapplied, oldest
  /// first, on top of them, the server applying one a tick: the first among _rocks where they are a tick after
  /// _serverTick, the next a tick after that. The drawn position does not move: the correction is held as an offset that
  /// Blend takes away.
  void Reconcile(const ShipFlightState& _serverState, int _serverCooldownTicks, std::span<const ShipCommand> _unapplied,
                 std::span<const Neuron::WorldRect> _obstaclesWorld, std::span<const Rock> _rocks = {},
                 std::uint32_t _serverTick = 0) noexcept;

  /// Takes _deltaMs off the blend: an offset is gone PREDICTION_BLEND_MS after the correction that set it.
  void Blend(std::uint64_t _deltaMs) noexcept;

  /// Where to draw the ship _tickFraction of the way from the last tick to this one, with what is left of the correction.
  [[nodiscard]] Neuron::WorldVector DrawnPositionWorld(float _tickFraction) const noexcept;

  /// True when the ship, as of the newest command flown, is inside a safe zone: its gun holds fire.
  [[nodiscard]] bool InSafeZone() const noexcept
  {
    return m_safeZones.InSafeZone(m_state.positionWorld);
  }
  /// The ship as of the newest command flown.
  [[nodiscard]] const ShipFlightState& State() const noexcept
  {
    return m_state;
  }
  [[nodiscard]] int LaserCooldownTicks() const noexcept
  {
    return m_laserCooldownTicks;
  }
  /// What is left of the server's corrections, added to where the ship is drawn.
  [[nodiscard]] Neuron::WorldVector CorrectionWorld() const noexcept
  {
    return m_correctionWorld;
  }

private:
  SafeZones m_safeZones;
  ShipFlightState m_state;
  Neuron::WorldVector m_previousPositionWorld; // a tick before m_state, to draw between
  Neuron::WorldVector m_correctionWorld;
  float m_blendLeftMs = 0.0f;
  int m_laserCooldownTicks = 0;
};

} // namespace Game
