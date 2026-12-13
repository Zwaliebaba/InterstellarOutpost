#include "pch.h"

#include "SimulatedSession.h"

#include <chrono>

namespace Game
{

SimulatedSession::SimulatedSession(std::unique_ptr<Neuron::Transport> _transport, std::uint64_t _pilotSeed,
                                   const Neuron::WorldRect& _areaWorld)
  : m_client(std::move(_transport)),
    m_pilot(_pilotSeed, _areaWorld)
{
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

  const ShipCommand command = m_haveSnapshot ? m_pilot.Next(m_latest) : ShipCommand{};
  static_cast<void>(m_client.SendCommand(command)); // a failure shows as IsConnected() turning false
}

void SimulatedSession::ResetStatistics()
{
  m_decodeNs.Clear();
  m_snapshotsReceived = 0;
  m_shipsSensed = 0;
}

} // namespace Game
