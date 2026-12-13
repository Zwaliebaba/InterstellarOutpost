// Where the server keeps the world between runs: the interface it writes through, and the two stores behind it (ADR-022).
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <span>
#include <string>
#include <vector>

namespace Game
{

/// What a store's Load found.
enum class WorldLoadOutcome : std::uint8_t
{
  Loaded, // the bytes of the last world saved
  Empty,  // nothing was ever saved: a fresh world
  Failed  // something is there and it could not be read; the error says why
};

/// Keeps the bytes of one world, as EncodeWorld makes them; what they mean is not its business. Save replaces what was
/// there as one step: a store never holds half of one save and half of another. Save is called from the checkpoint worker
/// and Load before the server starts, never both at once on one store.
class WorldStore
{
public:
  WorldStore() = default;
  WorldStore(const WorldStore&) = delete;
  WorldStore& operator=(const WorldStore&) = delete;
  WorldStore(WorldStore&&) = delete;
  WorldStore& operator=(WorldStore&&) = delete;
  virtual ~WorldStore() = default;

  /// Replaces the saved world with _bytes. False, with _outError saying why and the previous save intact, on failure.
  [[nodiscard]] virtual bool Save(std::span<const std::byte> _bytes, std::string& _outError) = 0;

  /// The saved world's bytes. On anything but Loaded, _outBytes is empty; on Failed, _outError says why.
  [[nodiscard]] virtual WorldLoadOutcome Load(std::vector<std::byte>& _outBytes, std::string& _outError) = 0;
};

/// A store in memory, for the tests and the measurement run. Safe to use from two threads.
class MemoryWorldStore final : public WorldStore
{
public:
  [[nodiscard]] bool Save(std::span<const std::byte> _bytes, std::string& _outError) override;
  [[nodiscard]] WorldLoadOutcome Load(std::vector<std::byte>& _outBytes, std::string& _outError) override;

  /// How many times Save has succeeded.
  [[nodiscard]] std::size_t SaveCount() const;

private:
  mutable std::mutex m_mutex;
  std::vector<std::byte> m_bytes;
  bool m_saved = false;
  std::size_t m_saveCount = 0;
};

/// A store in one file, written through Neuron::WriteFileDurably: a crash mid-save leaves the previous file. A file larger
/// than MAX_WORLD_FILE_BYTES is refused rather than read.
class FileWorldStore final : public WorldStore
{
public:
  explicit FileWorldStore(std::filesystem::path _path);

  [[nodiscard]] bool Save(std::span<const std::byte> _bytes, std::string& _outError) override;
  [[nodiscard]] WorldLoadOutcome Load(std::vector<std::byte>& _outBytes, std::string& _outError) override;

  [[nodiscard]] const std::filesystem::path& Path() const noexcept
  {
    return m_path;
  }

private:
  std::filesystem::path m_path;
};

} // namespace Game
