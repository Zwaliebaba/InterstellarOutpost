#include "pch.h"

#include "UniverseStore.h"

#include "DurableFile.h"
#include "UniverseRecord.h"

#include <utility>

namespace Game
{

bool MemoryUniverseStore::Save(std::span<const std::byte> _bytes, std::string&)
{
  const std::scoped_lock lock(m_mutex);
  m_bytes.assign(_bytes.begin(), _bytes.end());
  m_saved = true;
  ++m_saveCount;
  return true;
}

UniverseLoadOutcome MemoryUniverseStore::Load(std::vector<std::byte>& _outBytes, std::string&)
{
  const std::scoped_lock lock(m_mutex);
  _outBytes = m_saved ? m_bytes : std::vector<std::byte>();
  return m_saved ? UniverseLoadOutcome::Loaded : UniverseLoadOutcome::Empty;
}

std::size_t MemoryUniverseStore::SaveCount() const
{
  const std::scoped_lock lock(m_mutex);
  return m_saveCount;
}

FileUniverseStore::FileUniverseStore(std::filesystem::path _path)
  : m_path(std::move(_path))
{
}

bool FileUniverseStore::Save(std::span<const std::byte> _bytes, std::string& _outError)
{
  return Neuron::WriteFileDurably(m_path, _bytes, _outError);
}

UniverseLoadOutcome FileUniverseStore::Load(std::vector<std::byte>& _outBytes, std::string& _outError)
{
  switch (Neuron::ReadWholeFile(m_path, MAX_UNIVERSE_FILE_BYTES, _outBytes, _outError))
  {
  case Neuron::FileReadOutcome::Read:
    return UniverseLoadOutcome::Loaded;
  case Neuron::FileReadOutcome::Missing:
    return UniverseLoadOutcome::Empty;
  case Neuron::FileReadOutcome::Failed:
    break;
  }
  return UniverseLoadOutcome::Failed;
}

} // namespace Game
