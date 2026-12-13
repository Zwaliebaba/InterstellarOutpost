// A shot the client fires itself, ahead of the server's word for it (Design/MVP-Combat.md §5, ADR-013).
#pragma once

#include "FlightProtocol.h"
#include "RockBlocking.h"

#include <cstdint>
#include <span>

namespace Game
{

/// The own ship's shot as the client draws it: its line, and where along it the shot stops on a station or a rock, or runs
/// out. Stations never move and rocks drift where their entry says, so the stop is known when the shot leaves the gun.
/// Ships are not: the server alone says whether a shot struck one.
struct PredictedShot
{
  ShotFired shot;                // tick is the client's tick it was fired in; shotId is 0 until the server's arrives
  float endTicksInFlight = 0.0f; // drawn until it has flown this long
  bool endsOnStation = false;    // and then a hit plays, if it struck a station or a rock
  Neuron::WorldVector hitWorld;  // where: LASER_HIT_STANDOFF_TILES short of the face, as the server reports it
  bool hidden = false;           // gone into a ship drawn in its path, for the eye only
  bool finished = false;         // flown its whole way, and kept only until the server's shot is matched to it
};

/// The shot a ship at _shipWorld fires along _heading in client tick _tick, by command _sequence, against _stationsWorld
/// and _rocks: the same line the server steps, out to the end of its life or the first station or rock it enters. _rocks.tick
/// is the server tick that fires it; like the server, it sweeps the way to the muzzle against the rocks of that tick and each
/// tick's flight after against the rocks of that tick.
[[nodiscard]] PredictedShot PredictShot(std::uint32_t _tick, std::uint32_t _sequence, Neuron::WorldVector _shipWorld,
                                        Neuron::Direction _heading, std::span<const Neuron::WorldRect> _stationsWorld,
                                        const RockScene& _rocks = {}) noexcept;

} // namespace Game
