// Ships flown by orders: each order becomes the same ShipCommand a player sends (Design/MVP-Combat.md §4; ADR-011).
#pragma once

#include "Direction.h"
#include "FlightProtocol.h"
#include "IsoProjection.h"
#include "ShipFlight.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <variant>
#include <vector>

namespace Game
{

/// Fly to a point and stop there.
struct MoveToOrder
{
  Neuron::WorldVector pointWorld;
};

/// Fly to each point in turn, round and round, stopping briefly at each.
struct PatrolOrder
{
  std::vector<Neuron::WorldVector> pointsWorld;
  std::size_t nextIndex = 0;
};

/// Turn toward a ship, close to ATTACK_RANGE_TILES, hold there and fire whenever it is in front of the gun.
struct AttackOrder
{
  EntityId targetId = 0;
};

/// Keep FOLLOW_TILES behind a ship.
struct FollowOrder
{
  EntityId leaderId = 0;
};

using Order = std::variant<MoveToOrder, PatrolOrder, AttackOrder, FollowOrder>;

/// What an order needs to know of another ship: where it is and which way it faces.
struct ShipSighting
{
  Neuron::WorldVector positionWorld;
  Neuron::Direction facing = Neuron::Direction::D1;
};

/// Looks a ship up by id; nothing when it is not in the sector.
using ShipLookup = std::function<std::optional<ShipSighting>(EntityId)>;

/// The one of the 16 facings nearest the direction _offsetWorld points. _current when the offset is zero.
[[nodiscard]] Neuron::Direction FacingToward(Neuron::WorldVector _offsetWorld, Neuron::Direction _current) noexcept;

/// The turn that brings _current to _desired the shorter way; Right for an exact reversal, as on the keyboard.
[[nodiscard]] TurnInput TurnToward(Neuron::Direction _current, Neuron::Direction _desired) noexcept;

/// The angle between where a ship faces and _offsetWorld, in degrees from 0 to 180.
[[nodiscard]] float DegreesOffNose(Neuron::Direction _facing, Neuron::WorldVector _offsetWorld) noexcept;

/// Flies a ship by its order. Each tick it reads the ship and the sector and answers with a command; it keeps nothing a
/// player's client wouldn't, and the ship is flown by the same flight model under the same limits.
class OrderPilot
{
public:
  explicit OrderPilot(Order _order);

  void SetOrder(Order _order);

  [[nodiscard]] const Order& CurrentOrder() const noexcept
  {
    return m_order;
  }

  /// True once a MoveTo has arrived or an Attack's target has left the sector. A Patrol and a Follow are never done.
  [[nodiscard]] bool IsDone() const noexcept
  {
    return m_done;
  }

  /// This tick's command for a ship in _ship, finding other ships through _findShip.
  [[nodiscard]] ShipCommand NextCommand(const ShipFlightState& _ship, const ShipLookup& _findShip);

private:
  Order m_order;
  bool m_done = false;
};

} // namespace Game
