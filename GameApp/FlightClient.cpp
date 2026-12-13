#include "pch.h"

#include "FlightClient.h"

namespace Game
{

bool FlightClient::SendHello(const PlayerId& _playerId)
{
  return m_transport->Send(Encode(Hello{FLIGHT_PROTOCOL_VERSION, _playerId}));
}

bool FlightClient::SendCommand(const ShipCommand& _command)
{
  ShipCommand command = _command;
  command.sequence = ++m_lastSequence;
  if (!m_transport->Send(Encode(command)))
  {
    return false;
  }
  m_unapplied.push_back(command);
  return true;
}

bool FlightClient::Receive(WorldSnapshot& _outSnapshot)
{
  std::vector<std::byte> message;
  if (!m_transport->Receive(message))
  {
    return false;
  }
  // Anything else, a command included, is never something a server sends.
  const bool decoded = KindOf(message) == MessageKind::WorldSnapshot && Decode(message, _outSnapshot);
  if (!decoded)
  {
    m_transport->Close();
    return false;
  }
  std::erase_if(m_unapplied, [&](const ShipCommand& _command) { return _command.sequence <= _outSnapshot.lastAppliedSequence; });
  ApplyRockRecords(_outSnapshot, m_rocks);
  return true;
}

} // namespace Game
