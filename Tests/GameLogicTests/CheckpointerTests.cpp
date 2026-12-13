#include "pch.h"

#include "Checkpointer.h"
#include "UniverseRecord.h"
#include "UniverseStore.h"

#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

/// A store whose saves wait at a gate until the test opens it: a disk slower than the checkpoints.
class GatedStore final : public Game::UniverseStore
{
public:
  [[nodiscard]] bool Save(std::span<const std::byte> _bytes, std::string&) override
  {
    std::unique_lock lock(m_mutex);
    ++m_started;
    m_changed.notify_all();
    m_changed.wait(lock, [this] { return m_open; });
    m_saved.assign(_bytes.begin(), _bytes.end());
    ++m_finished;
    return true;
  }

  [[nodiscard]] Game::UniverseLoadOutcome Load(std::vector<std::byte>& _outBytes, std::string&) override
  {
    const std::scoped_lock lock(m_mutex);
    _outBytes = m_saved;
    return m_finished > 0 ? Game::UniverseLoadOutcome::Loaded : Game::UniverseLoadOutcome::Empty;
  }

  /// Waits until _count saves have started, and are waiting at the gate if it is shut.
  void WaitForSaves(int _count)
  {
    std::unique_lock lock(m_mutex);
    m_changed.wait(lock, [this, _count] { return m_started >= _count; });
  }

  void Open()
  {
    const std::scoped_lock lock(m_mutex);
    m_open = true;
    m_changed.notify_all();
  }

  [[nodiscard]] int Finished() const
  {
    const std::scoped_lock lock(m_mutex);
    return m_finished;
  }

private:
  mutable std::mutex m_mutex;
  std::condition_variable m_changed;
  bool m_open = false;
  int m_started = 0;
  int m_finished = 0;
  std::vector<std::byte> m_saved;
};

/// A store that refuses every save, with a reason, or throws.
class BrokenStore final : public Game::UniverseStore
{
public:
  explicit BrokenStore(bool _throws)
    : m_throws(_throws)
  {
  }

  [[nodiscard]] bool Save(std::span<const std::byte>, std::string& _outError) override
  {
    if (m_throws)
    {
      throw std::runtime_error("the disk caught fire");
    }
    _outError = "the disk is full";
    return false;
  }

  [[nodiscard]] Game::UniverseLoadOutcome Load(std::vector<std::byte>& _outBytes, std::string&) override
  {
    _outBytes.clear();
    return Game::UniverseLoadOutcome::Empty;
  }

private:
  bool m_throws = false;
};

[[nodiscard]] Game::UniverseRecord UniverseAtTick(std::uint32_t _tick)
{
  Game::UniverseRecord universe;
  universe.tick = _tick;
  return universe;
}

/// The tick of the universe _store holds.
[[nodiscard]] std::uint32_t SavedTick(Game::UniverseStore& _store)
{
  std::vector<std::byte> bytes;
  std::string error;
  Assert::IsTrue(_store.Load(bytes, error) == Game::UniverseLoadOutcome::Loaded);
  Game::UniverseRecord universe;
  Assert::IsTrue(Game::DecodeUniverse(bytes, universe, error));
  return universe.tick;
}

} // namespace

TEST_CLASS(CheckpointerTests)
{
public:
  TEST_METHOD(ItCheckpointsOnEveryMultipleOfItsInterval)
  {
    Game::MemoryUniverseStore store;
    Game::Checkpointer checkpointer(store, 10);
    int captures = 0;
    const auto capture = [&captures](std::uint32_t _tick)
    {
      return [&captures, _tick]
      {
        ++captures;
        return UniverseAtTick(_tick);
      };
    };
    for (std::uint32_t tick = 1; tick <= 25; ++tick)
    {
      const bool handed = checkpointer.Tick(tick, capture(tick));
      Assert::AreEqual(tick % 10 == 0, handed);
      Assert::IsTrue(checkpointer.Flush(UniverseAtTick(tick))); // waits for the worker, so none is skipped
    }
    Assert::AreEqual(2, captures);
    const Game::CheckpointStatistics statistics = checkpointer.Statistics();
    Assert::AreEqual(std::uint64_t{0}, statistics.skipped);
    Assert::AreEqual(std::size_t{2}, statistics.tickThreadNs.Count());
    Assert::AreEqual(std::uint64_t{2 + 25}, statistics.written); // two checkpoints and every flush
    Assert::AreEqual(Game::EncodeUniverse(UniverseAtTick(25)).size(), statistics.lastBytes);
    Assert::AreEqual(std::size_t{27}, statistics.workerNs.Count());
    Assert::IsTrue(checkpointer.LastError().empty());
  }

  TEST_METHOD(ASlowStoreMakesTheNextCheckpointSkipNotQueue)
  {
    GatedStore store;
    Game::Checkpointer checkpointer(store, 1);
    int captures = 0;
    Assert::IsTrue(checkpointer.Checkpoint(
      [&captures]
      {
        ++captures;
        return UniverseAtTick(1);
      }));
    store.WaitForSaves(1); // the worker is stuck in the first save
    for (int attempt = 0; attempt < 3; ++attempt)
    {
      Assert::IsFalse(checkpointer.Checkpoint(
        [&captures]
        {
          ++captures;
          return UniverseAtTick(2);
        }));
    }
    Assert::AreEqual(1, captures); // a skipped checkpoint does not even copy the universe
    Assert::AreEqual(std::uint64_t{3}, checkpointer.Statistics().skipped);
    Assert::AreEqual(0, store.Finished());

    store.Open();
    checkpointer.WaitForWorker();
    Assert::AreEqual(1, store.Finished());
    Assert::AreEqual(1u, SavedTick(store));
    Assert::IsTrue(checkpointer.Flush(UniverseAtTick(3)));
    Assert::AreEqual(2, store.Finished()); // the first, then the flush: nothing was queued between them
    Assert::AreEqual(3u, SavedTick(store));
  }

  TEST_METHOD(FlushWritesTheLatestAfterTheWorkerIsDone)
  {
    Game::MemoryUniverseStore store;
    Game::Checkpointer checkpointer(store, 1);
    Assert::IsTrue(checkpointer.Checkpoint([] { return UniverseAtTick(100); }));
    Assert::IsTrue(checkpointer.Flush(UniverseAtTick(101)));
    Assert::AreEqual(std::size_t{2}, store.SaveCount());
    Assert::AreEqual(101u, SavedTick(store));
  }

  TEST_METHOD(ARecordHandedOverIsWrittenEvenIfTheCheckpointerGoesAtOnce)
  {
    GatedStore store;
    {
      Game::Checkpointer checkpointer(store, 1);
      Assert::IsTrue(checkpointer.Checkpoint([] { return UniverseAtTick(7); }));
      store.Open();
    }
    Assert::AreEqual(1, store.Finished());
    Assert::AreEqual(7u, SavedTick(store));
  }

  TEST_METHOD(AFailedSaveIsReportedNotThrown)
  {
    BrokenStore store(false);
    Game::Checkpointer checkpointer(store, 1);
    Assert::IsTrue(checkpointer.Checkpoint([] { return UniverseAtTick(1); }));
    Assert::IsFalse(checkpointer.Flush(UniverseAtTick(2)));
    const Game::CheckpointStatistics statistics = checkpointer.Statistics();
    Assert::AreEqual(std::uint64_t{2}, statistics.failed);
    Assert::AreEqual(std::uint64_t{0}, statistics.written);
    Assert::AreEqual(std::string("the disk is full"), checkpointer.LastError());
  }

  TEST_METHOD(AThrowingStoreIsReportedNotThrown)
  {
    BrokenStore store(true);
    Game::Checkpointer checkpointer(store, 1);
    Assert::IsTrue(checkpointer.Checkpoint([] { return UniverseAtTick(1); }));
    Assert::IsFalse(checkpointer.Flush(UniverseAtTick(2))); // on this thread too, nothing escapes
    Assert::AreEqual(std::uint64_t{2}, checkpointer.Statistics().failed);
    Assert::IsTrue(checkpointer.LastError().find("the disk caught fire") != std::string::npos);
  }
};

} // namespace GameLogicTests
