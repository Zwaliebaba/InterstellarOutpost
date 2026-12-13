// The own ship, flown ahead of the server by the commands it has not applied yet (Design/MVP-Combat.md §5, ADR-013).
#pragma once

#include "FlightProtocol.h"
#include "ShipFlight.h"

#include <cstdint>
#include <span>

namespace Game
{

/// Flies the own ship on the client exactly as the server flies it, one command a tick, and takes the server's word for
/// it whenever a snapshot arrives. What the server corrects is not shown as a jump: the drawn ship keeps where it was and
/// the difference is blended away, unless it is PREDICTION_SNAP_TILES or more.
class ShipPrediction
{
public:
  /// A ship with no history: _state, its gun _laserCooldownTicks from ready, and nothing to blend.
  ShipPrediction(const ShipFlightState& _state, int _laserCooldownTicks) noexcept;

  /// One tick of _command, as the server's Fly runs it: fly, then count the gun down, then fire if the trigger is held and
  /// the gun is ready. True when it fires.
  bool Step(const ShipCommand& _command, std::span<const Neuron::WorldRect> _obstaclesWorld) noexcept;

  /// Takes the server's state and gun as of the last command it applied, and flies _unapplied, oldest first, on top of
  /// them. The drawn position does not move: the correction is held as an offset that Blend takes away.
  void Reconcile(const ShipFlightState& _serverState, int _serverCooldownTicks, std::span<const ShipCommand> _unapplied,
                 std::span<const Neuron::WorldRect> _obstaclesWorld) noexcept;

  /// Takes _deltaMs off the blend: an offset is gone PREDICTION_BLEND_MS after the correction that set it.
  void Blend(std::uint64_t _deltaMs) noexcept;

  /// Where to draw the ship _tickFraction of the way from the last tick to this one, with what is left of the correction.
  [[nodiscard]] Neuron::WorldVector DrawnPositionWorld(float _tickFraction) const noexcept;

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
  ShipFlightState m_state;
  Neuron::WorldVector m_previousPositionWorld; // a tick before m_state, to draw between
  Neuron::WorldVector m_correctionWorld;
  float m_blendLeftMs = 0.0f;
  int m_laserCooldownTicks = 0;
};

} // namespace Game
