#include "pch.h"

#include "FlightClient.h"

namespace Game
{

bool FlightClient::SendCommand(const ShipCommand& _command)
{
  return m_transport->Send(Encode(_command));
}

bool FlightClient::ReceiveSnapshot(ShipSnapshot& _outSnapshot)
{
  std::vector<std::byte> message;
  if (!m_transport->Receive(message))
  {
    return false;
  }
  if (!Decode(message, _outSnapshot))
  {
    m_transport->Close();
    return false;
  }
  return true;
}

} // namespace Game
