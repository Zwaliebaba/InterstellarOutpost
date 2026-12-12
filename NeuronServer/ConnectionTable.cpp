#include "pch.h"

#include "ConnectionTable.h"

namespace Neuron
{

ConnectionId ConnectionTable::Add(std::unique_ptr<Transport> _transport)
{
  const auto id = static_cast<ConnectionId>(m_nextId++);
  m_entries.push_back({id, std::move(_transport)});
  return id;
}

std::vector<ReceivedMessage> ConnectionTable::ReceiveAll()
{
  std::vector<ReceivedMessage> messages;
  for (Entry& entry : m_entries)
  {
    std::vector<std::byte> bytes;
    while (entry.transport->Receive(bytes))
    {
      messages.push_back({entry.id, std::move(bytes)});
      bytes.clear();
    }
  }
  return messages;
}

bool ConnectionTable::Send(ConnectionId _connection, std::span<const std::byte> _message)
{
  Entry* entry = Find(_connection);
  return entry != nullptr && entry->transport->Send(_message);
}

void ConnectionTable::Close(ConnectionId _connection) noexcept
{
  if (Entry* entry = Find(_connection); entry != nullptr)
  {
    entry->transport->Close();
  }
}

std::vector<ConnectionId> ConnectionTable::RemoveClosed()
{
  // One look at each connection: the other end may close it from another thread, and a connection forgotten without its
  // id being reported would leave the game holding a player nobody can reach. remove_if asks the predicate exactly once
  // per element.
  std::vector<ConnectionId> closed;
  std::erase_if(m_entries,
                [&closed](const Entry& _entry)
                {
                  if (_entry.transport->IsOpen())
                  {
                    return false;
                  }
                  closed.push_back(_entry.id);
                  return true;
                });
  return closed;
}

ConnectionTable::Entry* ConnectionTable::Find(ConnectionId _connection) noexcept
{
  const auto found = std::ranges::find(m_entries, _connection, &Entry::id);
  return found != m_entries.end() ? &*found : nullptr;
}

} // namespace Neuron
