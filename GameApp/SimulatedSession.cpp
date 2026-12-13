#include "pch.h"

#include "SimulatedSession.h"

#include "SnapshotTimeline.h"

#include <array>
#include <chrono>

namespace Game
{

namespace
{

/// SplitMix64, as SimulatedPilot's, but in a stream of its own (a different golden-ratio offset), so the id is not the
/// pilot's first random numbers.
[[nodiscard]] std::uint64_t NextIdBits(std::uint64_t& _state) noexcept
{
  _state += 0x9E3779B97F4A7C15ULL;
  std::uint64_t z = _state;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}

constexpr std::uint64_t PLAYER_ID_STREAM = 0x1D5EED1D5EED1D5EULL;

} // namespace

SimulatedSession::SimulatedSession(std::unique_ptr<Neuron::Transport> _transport, std::uint64_t _pilotSeed,
                                   const Neuron::WorldRect& _areaWorld)
  : m_client(std::move(_transport)),
    m_pilot(_pilotSeed, _areaWorld)
{
  static_cast<void>(m_client.SendHello(SessionPlayerId(_pilotSeed))); // a failure shows as IsConnected() turning false
}

PlayerId SimulatedSession::SessionPlayerId(std::uint64_t _pilotSeed) noexcept
{
  std::uint64_t state = _pilotSeed ^ PLAYER_ID_STREAM;
  std::array<std::byte, PlayerId::SIZE_BYTES> bytes{};
  for (std::size_t half = 0; half < 2; ++half)
  {
    const std::uint64_t bits = NextIdBits(state);
    for (std::size_t index = 0; index < 8; ++index)
    {
      bytes[half * 8 + index] = static_cast<std::byte>((bits >> (index * 8)) & 0xFFu);
    }
  }
  // 128 bits of zeros is the nil id; SplitMix64 gives it for no seed in practice, but a session must never send it.
  bytes[0] = PlayerId::FromBytes(bytes).IsNil() ? std::byte{1} : bytes[0];
  return PlayerId::FromBytes(bytes);
}

void SimulatedSession::Tick()
{
  if (!m_client.IsConnected())
  {
    return;
  }

  // Receive is where a snapshot is decoded, so it is the thing timed. The wait for a message that is not there is not.
  for (;;)
  {
    const auto start = std::chrono::steady_clock::now();
    const bool decoded = m_client.Receive(m_latest);
    const auto stop = std::chrono::steady_clock::now();
    if (!decoded)
    {
      break;
    }
    m_decodeNs.Add(std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count());
    ++m_snapshotsReceived;
    m_shipsSensed += m_latest.ships.size();
    m_haveSnapshot = true;
  }
  if (!m_client.IsConnected())
  {
    return; // a malformed snapshot closed it
  }

  ShipCommand command = m_haveSnapshot ? m_pilot.Next(m_latest) : ShipCommand{};
  // The pilot keeps no timeline and aims at the ships where the latest snapshot has them, but the server is told the view a
  // player's client would have, as far behind it: so a measurement rewinds shots as players' shots are rewound (ADR-033).
  const auto delayTicks = static_cast<std::uint32_t>(INTERPOLATION_DELAY_TICKS);
  command.viewTick = m_haveSnapshot && m_latest.tick > delayTicks ? m_latest.tick - delayTicks : 0;
  static_cast<void>(m_client.SendCommand(command)); // a failure shows as IsConnected() turning false
}

void SimulatedSession::ResetStatistics()
{
  m_decodeNs.Clear();
  m_snapshotsReceived = 0;
  m_shipsSensed = 0;
}

} // namespace Game
