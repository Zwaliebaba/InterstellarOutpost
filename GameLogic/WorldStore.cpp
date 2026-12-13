#include "pch.h"

#include "WorldStore.h"

#include "DurableFile.h"
#include "WorldRecord.h"

#include <utility>

namespace Game
{

bool MemoryWorldStore::Save(std::span<const std::byte> _bytes, std::string&)
{
  const std::scoped_lock lock(m_mutex);
  m_bytes.assign(_bytes.begin(), _bytes.end());
  m_saved = true;
  ++m_saveCount;
  return true;
}

WorldLoadOutcome MemoryWorldStore::Load(std::vector<std::byte>& _outBytes, std::string&)
{
  const std::scoped_lock lock(m_mutex);
  _outBytes = m_saved ? m_bytes : std::vector<std::byte>();
  return m_saved ? WorldLoadOutcome::Loaded : WorldLoadOutcome::Empty;
}

std::size_t MemoryWorldStore::SaveCount() const
{
  const std::scoped_lock lock(m_mutex);
  return m_saveCount;
}

FileWorldStore::FileWorldStore(std::filesystem::path _path)
  : m_path(std::move(_path))
{
}

bool FileWorldStore::Save(std::span<const std::byte> _bytes, std::string& _outError)
{
  return Neuron::WriteFileDurably(m_path, _bytes, _outError);
}

WorldLoadOutcome FileWorldStore::Load(std::vector<std::byte>& _outBytes, std::string& _outError)
{
  switch (Neuron::ReadWholeFile(m_path, MAX_WORLD_FILE_BYTES, _outBytes, _outError))
  {
  case Neuron::FileReadOutcome::Read:
    return WorldLoadOutcome::Loaded;
  case Neuron::FileReadOutcome::Missing:
    return WorldLoadOutcome::Empty;
  case Neuron::FileReadOutcome::Failed:
    break;
  }
  return WorldLoadOutcome::Failed;
}

} // namespace Game
