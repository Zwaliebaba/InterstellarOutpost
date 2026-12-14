// The client's end of the connection to the flight server (ADR-006).
#pragma once

#include "AsteroidBelt.h"
#include "FlightProtocol.h"
#include "PlayerId.h"
#include "Transport.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace Game
{

/// Sends the pilot's commands and hands back the server's snapshots. It keeps every command it has sent that the server
/// has not yet applied, which is what the client replays to predict its own ship (Design/MVP-Combat.md §5).
class FlightClient
{
public:
  explicit FlightClient(std::unique_ptr<Neuron::Transport> _transport) noexcept
    : m_transport(std::move(_transport))
  {
  }

  /// Says who the player is: the first thing to send, once, before any command (Design/MVP-Mining.md §2). The server
  /// closes a connection that sends anything else first. False once the connection is closed.
  [[nodiscard]] bool SendHello(const PlayerId& _playerId);

  /// Sends _command as the next in sequence, whatever its own sequence says: the first is 1. False once the connection is
  /// closed.
  [[nodiscard]] bool SendCommand(const ShipCommand& _command);

  /// Sends an order for one of the player's Miners (Design/MVP-Mining.md §5). Nothing is predicted: the Miner does as the
  /// server says, from the next tick, if the server takes the order at all. False once the connection is closed.
  [[nodiscard]] bool SendOrder(const OrderRequest& _request);

  /// Answers the Steward's offer to skip the tutorial (Design/Story.md §4, 1.1). The server takes it only while the player is on
  /// Contact. False once the connection is closed.
  [[nodiscard]] bool SendStoryRequest(const StoryRequest& _request);

  /// The oldest snapshot that has arrived. False when there is none. A malformed message from the server, or one a server
  /// does not send, closes the connection: the client has no way to know what else it got wrong. The commands the
  /// snapshot says were applied are forgotten, its rock records are applied to the belt (Rocks), and the player's own Miners
  /// in it are kept (OwnMiners). A Stockpile or StoryStatus that arrived before it is kept too (StockpileOre, Story).
  [[nodiscard]] bool Receive(SectorSnapshot& _outSnapshot);

  /// Every command sent and not yet applied by the server, as of the last snapshot received, oldest first.
  [[nodiscard]] std::span<const ShipCommand> UnappliedCommands() const noexcept
  {
    return m_unapplied;
  }

  /// The belt as the snapshots received so far have it, every rock whatever the sensors reach (ADR-023).
  [[nodiscard]] std::span<const Rock> Rocks() const noexcept
  {
    return m_rocks;
  }

  /// The ore in the player's stockpile, as the server last said; nothing before it has said.
  [[nodiscard]] std::optional<std::uint32_t> StockpileOre() const noexcept
  {
    return m_stockpileOre;
  }

  /// The goal of the tutorial story the player is on, and whether their Starbase is lit, as the server last said; nothing before
  /// it has said (ADR-035, ADR-037).
  [[nodiscard]] std::optional<StoryStatus> Story() const noexcept
  {
    return m_story;
  }

  /// The player's own Miners in the sector, as the last snapshot received has them, with their cargo and phase; a Miner
  /// waiting to come back after its destruction is not among them (Design/MVP-Mining.md §7).
  [[nodiscard]] std::span<const SensedShip> OwnMiners() const noexcept
  {
    return m_ownMiners;
  }

  /// Every one of the player's own Miners, as the last snapshot received has them, in the order the server made them: the
  /// ship each flies as, or how long a destroyed one has until it is back. Nothing before the first snapshot.
  [[nodiscard]] std::span<const MinerSlot> MinerSlots() const noexcept
  {
    return m_minerSlots;
  }

  /// The sequence of the last command sent; 0 before the first.
  [[nodiscard]] std::uint32_t LastSequence() const noexcept
  {
    return m_lastSequence;
  }

  [[nodiscard]] bool IsConnected() const noexcept
  {
    return m_transport->IsOpen();
  }

private:
  std::unique_ptr<Neuron::Transport> m_transport;
  std::vector<ShipCommand> m_unapplied;
  std::vector<Rock> m_rocks;
  std::vector<SensedShip> m_ownMiners;
  std::vector<MinerSlot> m_minerSlots;
  std::optional<std::uint32_t> m_stockpileOre;
  std::optional<StoryStatus> m_story;
  std::uint32_t m_lastSequence = 0;
};

} // namespace Game
