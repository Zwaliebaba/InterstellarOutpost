// A Miner's work (Design/MVP-Mining.md §4; ADR-024): its MineOrder or DockOrder flown through cutting ore, hauling it to the
// dock and unloading it, one tick at a time.
#pragma once

#include "AsteroidBelt.h"
#include "BeltSimulation.h"
#include "FlightProtocol.h"
#include "FlightTuning.h"
#include "IsoProjection.h"
#include "MiningTuning.h"
#include "OrderPilot.h"
#include "ShipFlight.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace Game
{

/// How far apart a player's Miners dock, in a row along x east of SHIP_START_WORLD: beside where the Frigate arrives and not in
/// front of it, so the three are not drawn over each other, and far enough east that the straight haul from anywhere in the
/// belt keeps a tile clear of the Starbase. They would not jam at one point, because ships of one owner and ships inside a
/// safe zone pass through each other (ADR-024).
inline constexpr float MINER_DOCK_SPACING_TILES = 2.5f;

/// How far from a rock's edge a Miner on its way to it means to stop: well inside MINING_RANGE_TILES, and outside the
/// Miner's collision square (half a diagonal is 0.57 tiles), so it stops short of the rock rather than against it.
inline constexpr float MINING_STANDOFF_TILES = 0.75f;

/// A Miner cuts one ore every this many ticks: MINING_ORE_PER_SECOND.
inline constexpr int MINING_CUT_TICKS = TICKS_PER_SECOND / MINING_ORE_PER_SECOND;
static_assert(TICKS_PER_SECOND % MINING_ORE_PER_SECOND == 0, "a Miner cuts a whole ore every whole number of ticks");

/// Where a player's Miner _minerIndex docks and unloads, its berth at the dock point: MINER_DOCK_SPACING_TILES and twice that
/// east of SHIP_START_WORLD, in front of the Starbase's east face and inside its safe zone (Design/MVP-Mining.md §4). Every
/// player's Miners share the same berths.
[[nodiscard]] Neuron::WorldVector MinerDockWorld(std::size_t _minerIndex) noexcept;

/// The rock of _rocks whose center is nearest _pointWorld at _tick, leaving out _excludedId; nothing when there is none.
[[nodiscard]] const Rock* NearestRock(std::span<const Rock> _rocks, Neuron::WorldVector _pointWorld, std::uint32_t _tick,
                                      RockId _excludedId = 0) noexcept;

/// What a Miner does in one tick.
struct MinerStep
{
  ShipCommand command;  // how it flies this tick; it never fires, having no gun
  int deliveredOre = 0; // unloaded at its dock point this tick, into its owner's stockpile
};

/// The work of one Miner: its order, where it is in the cycle (MinerPhase) and what its hold carries. Each tick it reads
/// where its ship is, cuts ore from the belt, unloads at the dock and says how to fly, with OrderPilot's steering, which does
/// not path-find (ADR-011).
/// - MineOrder: fly to within MINING_RANGE_TILES of the rock's edge and face it. Cut MINING_ORE_PER_SECOND into the hold
///   until it holds MINER_CAPACITY, or the rock is gone. Haul it to the dock point and unload it, then go back to the rock,
///   or to the nearest rock in the belt if it is gone; with the belt empty, wait docked. A rock gone before anything was cut
///   from it is replaced by the nearest at once. A Miner on its way that has moved less than STALL_TILES in STALL_TICKS
///   gives up on its rock for the next-nearest.
/// - DockOrder: fly to the dock point, unload whatever is in the hold, and wait there.
/// A MineOrder's rock becomes whichever rock the Miner turns to, so the order always names the rock it works.
class MinerWork
{
public:
  /// Docked and empty, with a DockOrder: a new Miner waits until it is ordered.
  MinerWork() = default;

  /// A Miner as it was kept: _order (a MineOrder or a DockOrder; anything else is taken as a DockOrder), _phase and
  /// _cargoOre, held between 0 and MINER_CAPACITY.
  MinerWork(const Order& _order, MinerPhase _phase, int _cargoOre) noexcept;

  /// Takes _order from the next Step on. False, changing nothing, for anything but a MineOrder or a DockOrder. The order the
  /// Miner already has changes nothing. A MineOrder sends a Miner that is cutting or on its way to the new rock, and one
  /// hauling home with room in its hold; a full one unloads first. A DockOrder sends it home.
  [[nodiscard]] bool SetOrder(const Order& _order) noexcept;

  /// One tick, for a Miner whose ship is in _ship and whose dock point is _dockWorld, among _belt's rocks at _tick. Cuts
  /// from _belt (BeltSimulation::Mine) while it is mining.
  [[nodiscard]] MinerStep Step(const ShipFlightState& _ship, Neuron::WorldVector _dockWorld, BeltSimulation& _belt, std::uint32_t _tick);

  /// The Miner was destroyed: its cargo is lost, and it comes back docked, with its order.
  void Lose() noexcept;

  [[nodiscard]] const Order& CurrentOrder() const noexcept
  {
    return m_order;
  }

  /// The rock its MineOrder names; 0 for a DockOrder.
  [[nodiscard]] RockId OrderRockId() const noexcept;

  [[nodiscard]] MinerPhase Phase() const noexcept
  {
    return m_phase;
  }

  [[nodiscard]] int CargoOre() const noexcept
  {
    return m_cargoOre;
  }

  /// Cutting ore now: what SensedShip::mining says.
  [[nodiscard]] bool IsMining() const noexcept
  {
    return m_phase == MinerPhase::Mining;
  }

private:
  /// Points the MineOrder at the rock nearest _pointWorld at _tick, leaving out _excludedId, and sets out for it. False, with
  /// the order as it was, when there is no such rock.
  [[nodiscard]] bool TurnToNearestRock(const BeltSimulation& _belt, Neuron::WorldVector _pointWorld, std::uint32_t _tick,
                                       RockId _excludedId) noexcept;
  /// Sets out for the order's rock from where it is now, with the stall clock started afresh.
  void SetOut() noexcept;
  /// True once the ship at _pointWorld has moved less than STALL_TILES in STALL_TICKS on its way to the rock.
  [[nodiscard]] bool HasStalled(Neuron::WorldVector _pointWorld, std::uint32_t _tick) noexcept;

  Order m_order = DockOrder{};
  MinerPhase m_phase = MinerPhase::Docked;
  int m_cargoOre = 0;
  int m_cutTicks = 0;                     // ticks of cutting toward the next ore
  bool m_stallAnchored = false;           // whether the two below are set: from the first tick of each leg to a rock
  Neuron::WorldVector m_stallAnchorWorld; // where the ship was when it last moved STALL_TILES on its way to the rock
  std::uint32_t m_stallAnchorTick = 0;    // and when
};

} // namespace Game
