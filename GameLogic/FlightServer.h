// The authoritative simulation of the sector: the server that owns every ship (ADR-006, ADR-010).
#pragma once

#include "CombatTuning.h"
#include "ConnectionTable.h"
#include "FlightProtocol.h"
#include "IsoProjection.h"
#include "LaserShots.h"
#include "ShipFlight.h"
#include "Transport.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

namespace Game
{

/// Owns the sector: every ship in it, each an entity, and every shot. Each connection flies one ship. Its commands are
/// queued and applied one a tick, in order; every SNAPSHOT_INTERVAL_TICKS the player is sent a WorldSnapshot of what their
/// side's sensors reach. Nothing here knows whether a connection is in memory or on a network, or that a renderer exists.
class FlightServer
{
public:
  explicit FlightServer(int _snapshotIntervalTicks = SNAPSHOT_INTERVAL_TICKS);

  /// A new player: a Frigate at the start of the field, flown from this connection.
  Neuron::ConnectionId Connect(std::unique_ptr<Neuron::Transport> _transport);

  /// One simulation tick (FlightTuning.h): read every command that has arrived, move the shots already in flight, give
  /// each ship its next command, step it and fire its gun if asked and ready, and pass on what happened to every player
  /// whose side senses it. On a snapshot tick, send each player theirs. A connection that sends something malformed is
  /// closed, and a closed connection's ship leaves the sector.
  void Tick();

  [[nodiscard]] std::size_t ShipCount() const noexcept
  {
    return m_ships.size();
  }

  [[nodiscard]] std::uint32_t CurrentTick() const noexcept
  {
    return m_tick;
  }

private:
  struct Ship
  {
    EntityId id = 0;
    Faction faction = PLAYER_FACTION;
    ShipClass shipClass = ShipClass::Frigate;
    ShipFlight flight;
    int laserCooldownTicks = 0;
  };

  struct Pilot
  {
    Neuron::ConnectionId connection;
    EntityId shipId = 0;
    std::deque<ShipCommand> queuedCommands; // arrived and not yet applied, oldest first, at most COMMAND_QUEUE_LIMIT
    ShipCommand command;                    // the one applied last, repeated while the queue is empty
    std::vector<EntityId> sensed;           // the ships in the last snapshot, for the sensors' hysteresis
    std::vector<ShotFired> shotsFired;      // what this player's side sensed since the last snapshot
    std::vector<ShotEnded> shotsEnded;
  };

  void ReadCommands();
  void RemoveDeparted();
  [[nodiscard]] Ship& ShipOf(const Pilot& _pilot) noexcept;
  /// Where every ship of _faction is: what that side's sensors see from.
  [[nodiscard]] std::vector<Neuron::WorldVector> ObserversWorld(Faction _faction) const;
  void PassOn(std::span<const ShotFired> _fired, std::span<const ShotEnded> _ended);
  void SendSnapshots();

  Neuron::ConnectionTable m_connections;
  std::vector<Ship> m_ships;
  std::vector<Pilot> m_pilots;
  std::vector<Neuron::WorldRect> m_obstaclesWorld;
  LaserShots m_shots;
  int m_snapshotIntervalTicks = SNAPSHOT_INTERVAL_TICKS;
  std::uint32_t m_tick = 0;
  EntityId m_nextEntityId = 1;
};

} // namespace Game
