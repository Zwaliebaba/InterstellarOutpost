#include "pch.h"

#include "UniverseRecord.h"
#include "UniverseStore.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

/// A folder of its own under the system's temporary folder, removed with everything in it at the end of the test.
class TemporaryFolder
{
public:
  TemporaryFolder()
    : m_path(std::filesystem::temp_directory_path() /
             ("UniverseStoreTests-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())))
  {
    std::filesystem::create_directories(m_path);
  }

  TemporaryFolder(const TemporaryFolder&) = delete;
  TemporaryFolder& operator=(const TemporaryFolder&) = delete;
  TemporaryFolder(TemporaryFolder&&) = delete;
  TemporaryFolder& operator=(TemporaryFolder&&) = delete;

  ~TemporaryFolder()
  {
    try
    {
      std::error_code ignored;
      std::filesystem::remove_all(m_path, ignored);
    }
    catch (...)
    {
      // A destructor must not throw, and even the error_code overload of remove_all copies paths, which can allocate.
      // The folder is temporary, so a cleanup that fails is ignored.
      return;
    }
  }

  [[nodiscard]] const std::filesystem::path& Path() const noexcept
  {
    return m_path;
  }

private:
  std::filesystem::path m_path;
};

/// A small universe, so a test can tell one save from another by its tick.
[[nodiscard]] std::vector<std::byte> UniverseAtTick(std::uint32_t _tick)
{
  Game::UniverseRecord universe;
  universe.tick = _tick;
  universe.drones.resize(2);
  universe.drones[1].ship.hull = 12.0f;
  return Game::EncodeUniverse(universe);
}

/// What any store must do: empty before the first save, then the last save, whole.
void AssertBehavesAsAStore(Game::UniverseStore& _store)
{
  std::vector<std::byte> bytes{std::byte{1}};
  std::string error;
  Assert::IsTrue(_store.Load(bytes, error) == Game::UniverseLoadOutcome::Empty);
  Assert::IsTrue(bytes.empty());

  Assert::IsTrue(_store.Save(UniverseAtTick(10), error));
  Assert::IsTrue(_store.Save(UniverseAtTick(20), error));
  Assert::IsTrue(_store.Load(bytes, error) == Game::UniverseLoadOutcome::Loaded);
  Assert::IsTrue(bytes == UniverseAtTick(20));
  Game::UniverseRecord universe;
  Assert::IsTrue(Game::DecodeUniverse(bytes, universe, error));
  Assert::AreEqual(20u, universe.tick);
  Assert::AreEqual(12.0f, universe.drones[1].ship.hull);
}

} // namespace

TEST_CLASS(UniverseStoreTests)
{
public:
  TEST_METHOD(TheMemoryStoreKeepsTheLastSave)
  {
    Game::MemoryUniverseStore store;
    AssertBehavesAsAStore(store);
    Assert::AreEqual(std::size_t{2}, store.SaveCount());
  }

  TEST_METHOD(TheFileStoreKeepsTheLastSaveInItsFile)
  {
    const TemporaryFolder folder;
    const std::filesystem::path path = folder.Path() / "Universe.dat";
    {
      Game::FileUniverseStore store(path);
      Assert::IsTrue(store.Path() == path);
      AssertBehavesAsAStore(store);
    }
    // Another store on the same file, as the next run of the game: the universe is there.
    Game::FileUniverseStore again(path);
    std::vector<std::byte> bytes;
    std::string error;
    Assert::IsTrue(again.Load(bytes, error) == Game::UniverseLoadOutcome::Loaded);
    Assert::IsTrue(bytes == UniverseAtTick(20));
  }

  TEST_METHOD(TheFileStoreFailsWithoutTouchingWhatItCannotRead)
  {
    const TemporaryFolder folder;
    // Something that is not a file where the universe should be: a failure, not a fresh universe, and it is left as it is.
    const std::filesystem::path notAFile = folder.Path() / "Universe.dat";
    std::filesystem::create_directories(notAFile);
    Game::FileUniverseStore store(notAFile);
    std::vector<std::byte> bytes;
    std::string error;
    Assert::IsTrue(store.Load(bytes, error) == Game::UniverseLoadOutcome::Failed);
    Assert::IsFalse(error.empty());
    Assert::IsTrue(std::filesystem::is_directory(notAFile));

    // A file that is there is handed over whatever it holds: telling a universe from damage is DecodeUniverse's job.
    const std::filesystem::path damaged = folder.Path() / "Damaged.dat";
    {
      std::ofstream file(damaged, std::ios::binary);
      file << "not a universe";
    }
    Game::FileUniverseStore damagedStore(damaged);
    Assert::IsTrue(damagedStore.Load(bytes, error) == Game::UniverseLoadOutcome::Loaded);
    Assert::AreEqual(std::size_t{14}, bytes.size());
    Game::UniverseRecord universe;
    Assert::IsFalse(Game::DecodeUniverse(bytes, universe, error));

    // A store whose folder is not there cannot save, and says so.
    Game::FileUniverseStore nowhere(folder.Path() / "Missing" / "Universe.dat");
    error.clear();
    Assert::IsFalse(nowhere.Save(UniverseAtTick(1), error));
    Assert::IsFalse(error.empty());
  }
};

} // namespace GameLogicTests
