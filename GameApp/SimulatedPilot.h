// The flying of a simulated player: a seeded pilot that wanders its area and shoots what it meets (Design/MVP-Network.md §2).
#pragma once

#include "FlightProtocol.h"
#include "IsoProjection.h"

#include <cstdint>

namespace Game
{

/// Stands in for a human at the controls, for the measurement run. It sees what a player sees, the latest SectorSnapshot,
/// and asks for what a player can ask for: a throttle step, a turn step and the trigger. It holds a throttle setting for a
/// random 1 to 4 seconds, steers for a random point inside its area, and fires whenever another ship is within half a
/// facing step of its nose and within the laser's range. Whenever it is outside its area it steers back in. Everything
/// random comes from a SplitMix64 generator seeded at construction, so one seed and one run of snapshots give one run of
/// commands on every compiler and platform.
class SimulatedPilot
{
public:
  SimulatedPilot(std::uint64_t _seed, const Neuron::WorldRect& _areaWorld) noexcept;

  /// The command for the next tick, from the latest snapshot. Its sequence is left at 0: the client numbers commands. While
  /// the snapshot says the pilot has no ship, the command is neutral.
  [[nodiscard]] ShipCommand Next(const SectorSnapshot& _latest) noexcept;

private:
  [[nodiscard]] std::uint64_t NextRandom() noexcept;
  /// Evenly from 0 up to, but not including, 1.
  [[nodiscard]] float NextUnit() noexcept;
  [[nodiscard]] Neuron::WorldVector RandomPointWorld() noexcept;
  /// Picks a new throttle setting and how long to keep it.
  void RenewThrottle() noexcept;

  Neuron::WorldRect m_areaWorld;
  std::uint64_t m_randomState;
  Neuron::WorldVector m_targetWorld;
  float m_targetSpeedTilesPerSecond = 0.0f;
  int m_holdTicksLeft = 0; // until the throttle setting is renewed; 0 before the first call
};

} // namespace Game
