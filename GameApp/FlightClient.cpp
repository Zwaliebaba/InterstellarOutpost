#include "pch.h"

#include "FlightClient.h"

namespace Game
{

bool FlightClient::SendCommand(const ShipCommand& _command)
{
  return m_transport->Send(Encode(_command));
}

bool FlightClient::Receive(ServerMessage& _outMessage)
{
  std::vector<std::byte> message;
  if (!m_transport->Receive(message))
  {
    return false;
  }
  // Anything else, a command included, is never something a server sends.
  bool decoded = false;
  const std::optional<MessageKind> kind = KindOf(message);
  if (kind == MessageKind::ShipSnapshot)
  {
    ShipSnapshot snapshot;
    decoded = Decode(message, snapshot);
    _outMessage = snapshot;
  }
  else if (kind == MessageKind::ShotSnapshot)
  {
    ShotSnapshot snapshot;
    decoded = Decode(message, snapshot);
    _outMessage = std::move(snapshot);
  }
  if (!decoded)
  {
    m_transport->Close();
  }
  return decoded;
}

} // namespace Game
