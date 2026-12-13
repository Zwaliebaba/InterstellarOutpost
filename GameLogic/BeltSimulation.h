// The asteroid belt as the server simulates it (Design/MVP-Mining.md §3; ADR-023): rocks entering, drifting out and being
// mined, from a seeded generator whose state is kept with the belt.
#pragma once

#include "AsteroidBelt.h"
#include "ByteReader.h"
#include "ByteWriter.h"
#include "FlightProtocol.h"

#include <cstdint>
#include <vector>

namespace Game
{

/// The seed of the MVP sector's belt when there is no saved one to restore.
inline constexpr std::uint64_t MVP_BELT_SEED = 0x4265'6C74'0000'0001ULL;

/// Everything a BeltSimulation is: enough to rebuild one exactly, which is what the universe store keeps (§2). A belt
/// restored from it goes on as the one captured would have.
struct BeltState
{
  std::vector<Rock> rocks;          // in the order they entered, which is the order of their ids
  RockId nextRockId = 1;            // the next rock's; ids are never reused
  std::uint32_t nextRefillTick = 0; // the tick the next rock is due to enter on
  std::uint64_t randomState = 0;    // the generator's whole state: SplitMix64's one word
};

/// What happened to the belt since it was last asked: the snapshot's rock records, before they go to every player.
struct BeltEvents
{
  std::vector<RockEntered> entered;
  std::vector<RockChanged> changed;
  std::vector<RockGone> gone;
};

/// The belt of one sector. It holds BELT_START_ROCKS when made, spread along its length. Every BELT_REFILL_TICKS a rock
/// enters at the upstream end, at a random place across the width and of a random size, unless the belt holds
/// BELT_MAX_ROCKS. A rock whose center passes the downstream end is gone, mined or not. Mining shrinks a rock through the
/// sizes by the ore left and removes it at none. Everything random comes from one SplitMix64 generator, so one seed gives
/// one belt.
class BeltSimulation
{
public:
  /// A fresh belt at _tick, from _seed: its start rocks entered on _tick, its first refill BELT_REFILL_TICKS later.
  explicit BeltSimulation(std::uint64_t _seed = MVP_BELT_SEED, std::uint32_t _tick = 0);

  /// Brings the belt to _tick, a tick no earlier than the last: every refill due by then is made, each rock entering on the
  /// tick it was due, and every rock that has left the downstream end is removed.
  void Step(std::uint32_t _tick);

  /// Cuts up to _oreWanted from the rock _rockId, and says how much it took: none if there is no such rock. The rock changes
  /// size as its ore falls below each threshold and is gone when none is left.
  int Mine(RockId _rockId, int _oreWanted);

  /// Every rock in the belt, in the order they entered.
  [[nodiscard]] const std::vector<Rock>& Rocks() const noexcept
  {
    return m_state.rocks;
  }

  /// The rock _rockId, or nothing if it is not in the belt.
  [[nodiscard]] const Rock* FindRock(RockId _rockId) const noexcept;

  /// Every rock that entered, changed size or went since the last call, each kind in the order it happened. A new belt's
  /// start rocks count as entered.
  [[nodiscard]] BeltEvents TakeEvents();

  [[nodiscard]] BeltState Capture() const
  {
    return m_state;
  }

  /// Becomes the belt _state was captured from. Events not yet taken are dropped.
  void Restore(const BeltState& _state);

private:
  /// SplitMix64: a fixed, portable sequence for a seed, as SimulatedPilot and DelayedTransport use.
  [[nodiscard]] std::uint64_t NextRandom() noexcept;
  /// A float in [0, 1), the same everywhere.
  [[nodiscard]] float NextUnit() noexcept;
  /// A rock of random size entering on _tick, _alongTiles along the belt, at the first of BELT_PLACEMENT_TRIES random places
  /// across it where it overlaps no other rock, or the last tried. _alongSpanTiles above 0 lets each try vary along too.
  void Enter(std::uint32_t _tick, float _alongTiles, float _alongSpanTiles);

  BeltState m_state;
  BeltEvents m_events;
};

/// Writes _state for the universe store: the generator's state, the next id and refill tick, then each rock.
void EncodeBelt(Neuron::ByteWriter& _writer, const BeltState& _state);

/// Reads what EncodeBelt wrote. False, with _outState untouched, unless it reads a whole, sound belt: each rock's size the
/// one its ore makes it, its ore 1 to ROCK_ORE_LARGE, its entry point finite, and the ids in increasing order, below the next
/// one.
[[nodiscard]] bool DecodeBelt(Neuron::ByteReader& _reader, BeltState& _outState);

} // namespace Game
