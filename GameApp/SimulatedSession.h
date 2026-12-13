// A client with no window: one simulated player's side of a connection (Design/MVP-Network.md §2).
#pragma once

#include "FlightClient.h"
#include "IsoProjection.h"
#include "PlayerId.h"
#include "SimulatedPilot.h"
#include "TickStatistics.h"
#include "Transport.h"

#include <cstdint>
#include <memory>

namespace Game
{

/// One simulated player. It talks to the server through the same FlightClient a player's client uses, with no prediction and
/// no drawing, and a SimulatedPilot at the controls. Each Tick it takes in every snapshot that has arrived, timing each
/// decode (FlightClient::Receive, which includes taking the message from the transport), and sends one command. The
/// decode is client cost, so it is timed here and never added to the server's.
class SimulatedSession
{
public:
  /// _pilotSeed and _areaWorld are the SimulatedPilot's. Sends the Hello at once, with the player id SessionPlayerId(_pilotSeed).
  SimulatedSession(std::unique_ptr<Neuron::Transport> _transport, std::uint64_t _pilotSeed, const Neuron::WorldRect& _areaWorld);

  /// The player id of the session seeded _pilotSeed: never nil, the same for the same seed, and different for different seeds
  /// (it is 128 bits of SplitMix64 from the seed).
  [[nodiscard]] static PlayerId SessionPlayerId(std::uint64_t _pilotSeed) noexcept;

  /// One client tick: decodes every snapshot that has arrived, then sends the pilot's command for the latest, or a neutral
  /// one before the first snapshot has come. The command's view tick is the latest snapshot's tick less
  /// INTERPOLATION_DELAY_TICKS, where a player's client would draw the other ships; 0 before the first. Does nothing once the
  /// connection is closed.
  void Tick();

  /// Forgets the figures below, as at the end of a warm-up. The latest snapshot is kept: the pilot still flies by it.
  void ResetStatistics();

  /// Snapshots decoded since the start or the last ResetStatistics.
  [[nodiscard]] std::uint64_t SnapshotsReceived() const noexcept
  {
    return m_snapshotsReceived;
  }

  /// The ships in all of those snapshots together, as the messages list them: the session's own is in each.
  [[nodiscard]] std::uint64_t ShipsSensedTotal() const noexcept
  {
    return m_shipsSensed;
  }

  /// ShipsSensedTotal() per snapshot.
  [[nodiscard]] double MeanShipsSensed() const noexcept
  {
    return m_snapshotsReceived == 0 ? 0.0 : static_cast<double>(m_shipsSensed) / static_cast<double>(m_snapshotsReceived);
  }

  /// How long each of those snapshots took to decode, in nanoseconds on a steady clock.
  [[nodiscard]] const Neuron::TickStatistics& DecodeStatisticsNs() const noexcept
  {
    return m_decodeNs;
  }

  /// False once the connection has closed. A snapshot that does not decode closes it (FlightClient::Receive), so a malformed
  /// one from the server shows here, as does the server closing the connection.
  [[nodiscard]] bool IsConnected() const noexcept
  {
    return m_client.IsConnected();
  }

private:
  FlightClient m_client;
  SimulatedPilot m_pilot;
  SectorSnapshot m_latest;
  bool m_haveSnapshot = false;
  Neuron::TickStatistics m_decodeNs;
  std::uint64_t m_snapshotsReceived = 0;
  std::uint64_t m_shipsSensed = 0;
};

} // namespace Game
