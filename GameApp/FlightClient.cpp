#include "pch.h"

#include "FlightClient.h"

namespace Game
{

bool FlightClient::SendCommand(const ShipCommand& _command)
{
  ShipCommand command = _command;
  command.sequence = ++m_lastSequence;
  return m_transport->Send(Encode(command));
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
  }
  return decoded;
}

} // namespace Game
