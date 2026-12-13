#include "pch.h"

#include "FlightClient.h"

#include <algorithm>
#include <iterator>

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

bool FlightClient::SendOrder(const OrderRequest& _request)
{
  return m_transport->Send(Encode(_request));
}

bool FlightClient::SendStoryRequest(const StoryRequest& _request)
{
  return m_transport->Send(Encode(_request));
}

bool FlightClient::Receive(SectorSnapshot& _outSnapshot)
{
  std::vector<std::byte> message;
  while (m_transport->Receive(message))
  {
    // The stockpile comes on its own, and is kept: the snapshot after it, if one has arrived, is what this returns.
    Stockpile stockpile;
    if (KindOf(message) == MessageKind::Stockpile && Decode(message, stockpile))
    {
      m_stockpileOre = stockpile.ore;
      continue;
    }
    // So does the story's step.
    StoryStatus story;
    if (KindOf(message) == MessageKind::StoryStatus && Decode(message, story))
    {
      m_story = story.step;
      continue;
    }
    // Anything else, a command included, is never something a server sends.
    const bool decoded = KindOf(message) == MessageKind::SectorSnapshot && Decode(message, _outSnapshot);
    if (!decoded)
    {
      m_transport->Close();
      return false;
    }
    std::erase_if(m_unapplied, [&](const ShipCommand& _command) { return _command.sequence <= _outSnapshot.lastAppliedSequence; });
    ApplyRockRecords(_outSnapshot, m_rocks);
    m_ownMiners.clear();
    std::ranges::copy_if(_outSnapshot.ships, std::back_inserter(m_ownMiners),
                         [](const SensedShip& _ship) { return _ship.ownedByYou && _ship.shipClass == ShipClass::Miner; });
    m_minerSlots = _outSnapshot.minerSlots;
    return true;
  }
  return false;
}

} // namespace Game
