#include "pch.h"

#include "Mining.h"

#include "CombatTuning.h"
#include "StationField.h"

namespace Game
{

namespace
{

[[nodiscard]] ShipCommand Stop() noexcept
{
  ShipCommand command;
  command.throttle = ThrottleInput::Lower;
  return command;
}

/// Flies to _dockWorld and stops there: still once within ARRIVE_TILES, as a MoveTo is.
[[nodiscard]] ShipCommand FlyHome(const ShipFlightState& _ship, Neuron::WorldVector _dockWorld) noexcept
{
  return Neuron::Length(_dockWorld - _ship.positionWorld) <= ARRIVE_TILES ? Stop() : SteerTo(_ship, _dockWorld, 0.0f);
}

} // namespace

Neuron::WorldVector MinerDockWorld(std::size_t _minerIndex) noexcept
{
  const float offsetTiles = MINER_DOCK_SPACING_TILES * static_cast<float>(_minerIndex % MINERS_PER_PLAYER + 1);
  return SHIP_START_WORLD + Neuron::WorldVector{offsetTiles, 0.0f};
}

const Rock* NearestRock(std::span<const Rock> _rocks, Neuron::WorldVector _pointWorld, std::uint32_t _tick, RockId _excludedId) noexcept
{
  const Rock* nearest = nullptr;
  float nearestTiles = 0.0f;
  for (const Rock& rock : _rocks)
  {
    const float distanceTiles = Neuron::Length(RockPositionWorld(rock, static_cast<double>(_tick)) - _pointWorld);
    if (rock.id != _excludedId && (nearest == nullptr || distanceTiles < nearestTiles))
    {
      nearest = &rock;
      nearestTiles = distanceTiles;
    }
  }
  return nearest;
}

MinerWork::MinerWork(const Order& _order, MinerPhase _phase, int _cargoOre) noexcept
  : m_phase(_phase),
    m_cargoOre(std::clamp(_cargoOre, 0, MINER_CAPACITY))
{
  if (const auto* mine = std::get_if<MineOrder>(&_order))
  {
    m_order = *mine;
  }
}

bool MinerWork::SetOrder(const Order& _order) noexcept
{
  if (const auto* mine = std::get_if<MineOrder>(&_order))
  {
    const auto* current = std::get_if<MineOrder>(&m_order);
    if (current != nullptr && current->rockId == mine->rockId)
    {
      return true;
    }
    m_order = *mine;
    // Docked, it sets out on its next Step; full, it unloads first.
    if (m_phase == MinerPhase::ToRock || m_phase == MinerPhase::Mining || (m_phase == MinerPhase::Hauling && m_cargoOre < MINER_CAPACITY))
    {
      SetOut();
    }
    return true;
  }
  if (std::holds_alternative<DockOrder>(_order))
  {
    if (!std::holds_alternative<DockOrder>(m_order))
    {
      m_order = DockOrder{};
      if (m_phase != MinerPhase::Docked)
      {
        m_phase = MinerPhase::Hauling;
      }
    }
    return true;
  }
  return false;
}

RockId MinerWork::OrderRockId() const noexcept
{
  const auto* mine = std::get_if<MineOrder>(&m_order);
  return mine != nullptr ? mine->rockId : 0;
}

void MinerWork::Lose() noexcept
{
  m_phase = MinerPhase::Docked;
  m_cargoOre = 0;
  m_cutTicks = 0;
  m_stallAnchored = false;
}

void MinerWork::SetOut() noexcept
{
  m_phase = MinerPhase::ToRock;
  m_stallAnchored = false;
}

bool MinerWork::TurnToNearestRock(const BeltSimulation& _belt, Neuron::WorldVector _pointWorld, std::uint32_t _tick,
                                  RockId _excludedId) noexcept
{
  const Rock* rock = NearestRock(_belt.Rocks(), _pointWorld, _tick, _excludedId);
  if (rock == nullptr)
  {
    return false;
  }
  m_order = MineOrder{rock->id};
  SetOut();
  return true;
}

bool MinerWork::HasStalled(Neuron::WorldVector _pointWorld, std::uint32_t _tick) noexcept
{
  if (!m_stallAnchored || Neuron::Length(_pointWorld - m_stallAnchorWorld) >= STALL_TILES)
  {
    m_stallAnchored = true;
    m_stallAnchorWorld = _pointWorld;
    m_stallAnchorTick = _tick;
    return false;
  }
  return _tick - m_stallAnchorTick >= static_cast<std::uint32_t>(STALL_TICKS);
}

MinerStep MinerWork::Step(const ShipFlightState& _ship, Neuron::WorldVector _dockWorld, BeltSimulation& _belt, std::uint32_t _tick)
{
  MinerStep step;
  const Neuron::WorldVector shipWorld = _ship.positionWorld;
  const bool mineOrder = std::holds_alternative<MineOrder>(m_order);

  // A DockOrder flies home from wherever the Miner is in the cycle.
  if (!mineOrder && m_phase != MinerPhase::Docked)
  {
    m_phase = MinerPhase::Hauling;
  }
  if (m_phase == MinerPhase::Docked)
  {
    // Ore in the hold of a docked Miner, which only a kept universe can make, is unloaded on the way out.
    if (m_cargoOre > 0)
    {
      m_phase = MinerPhase::Hauling;
    }
    else if (!mineOrder || (_belt.FindRock(OrderRockId()) == nullptr && !TurnToNearestRock(_belt, _dockWorld, _tick, 0)))
    {
      step.command = FlyHome(_ship, _dockWorld); // waiting: for an order, or for a rock to enter an empty belt
      return step;
    }
    else
    {
      SetOut();
    }
  }
  if (m_phase == MinerPhase::Hauling)
  {
    if (Neuron::Length(_dockWorld - shipWorld) > ARRIVE_TILES)
    {
      step.command = SteerTo(_ship, _dockWorld, 0.0f);
      return step;
    }
    // Unloaded at once; a MineOrder sets out again on the next tick.
    step.deliveredOre = std::exchange(m_cargoOre, 0);
    m_phase = MinerPhase::Docked;
    step.command = Stop();
    return step;
  }

  // On its way to the rock or cutting it: both need the rock. One that has gone sends a Miner with ore home with it, and
  // turns any other to the nearest; with none left in the belt, it goes home to wait.
  if (_belt.FindRock(OrderRockId()) == nullptr)
  {
    const bool haulFirst = m_phase == MinerPhase::Mining && m_cargoOre > 0;
    if (haulFirst || !TurnToNearestRock(_belt, shipWorld, _tick, 0))
    {
      m_phase = MinerPhase::Hauling;
      step.command = SteerTo(_ship, _dockWorld, 0.0f);
      return step;
    }
  }
  const Rock* rock = _belt.FindRock(OrderRockId());
  const Neuron::WorldVector rockWorld = RockPositionWorld(*rock, static_cast<double>(_tick));
  const Neuron::WorldVector offsetWorld = rockWorld - shipWorld;
  const float radiusTiles = RockRadiusTiles(rock->size);
  const bool inRange = Neuron::Length(offsetWorld) - radiusTiles <= MINING_RANGE_TILES;
  const Neuron::Direction facingRock = FacingToward(offsetWorld, _ship.facing);

  if (m_phase == MinerPhase::Mining && !inRange)
  {
    SetOut(); // the rock has drifted away from it, or it was pushed off: close in again
  }
  if (m_phase == MinerPhase::ToRock)
  {
    if (!inRange || _ship.facing != facingRock)
    {
      if (!inRange && HasStalled(shipWorld, _tick))
      {
        // Held up, by a rock in the way most likely: the next-nearest rock instead, flown to from the next tick.
        if (!TurnToNearestRock(_belt, shipWorld, _tick, rock->id))
        {
          m_stallAnchored = false;
        }
      }
      step.command = SteerTo(_ship, rockWorld, radiusTiles + MINING_STANDOFF_TILES);
      return step;
    }
    m_phase = MinerPhase::Mining;
  }

  // Cutting: held still, facing the rock, one ore every MINING_CUT_TICKS.
  step.command = Stop();
  step.command.turn = TurnToward(_ship.facing, facingRock);
  if (++m_cutTicks >= MINING_CUT_TICKS)
  {
    m_cutTicks = 0;
    m_cargoOre += _belt.Mine(rock->id, 1); // the rock may be gone after this: it is not read again
  }
  if (m_cargoOre >= MINER_CAPACITY)
  {
    m_phase = MinerPhase::Hauling;
  }
  return step;
}

} // namespace Game
