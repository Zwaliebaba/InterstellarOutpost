// Checkpoints of the universe: copied on the tick thread, encoded and saved on one worker, so a slow disk never stalls a tick
// (Design/MVP-Mining.md §2, ADR-022).
#pragma once

#include "TickStatistics.h"
#include "UniverseRecord.h"
#include "UniverseStore.h"

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>

namespace Game
{

/// How often the server checkpoints the universe: every 5 s at 60 Hz. A crash loses at most this much (Design/MVP-Mining.md §0, 11).
inline constexpr int CHECKPOINT_TICKS = 300;

/// What the checkpoints have cost and done so far. Times are in nanoseconds on a steady clock.
struct CheckpointStatistics
{
  Neuron::TickStatistics tickThreadNs; // each checkpoint handed over: the capture and the hand-off, on the tick thread
  Neuron::TickStatistics encodeNs;     // each write: EncodeUniverse
  Neuron::TickStatistics saveNs;       // each write: the store's Save, for a file the write, the flush and the rename
  Neuron::TickStatistics workerNs;     // each write: the two together
  std::uint64_t written = 0;           // saves that succeeded
  std::uint64_t failed = 0;            // saves that failed or threw
  std::uint64_t skipped = 0;           // checkpoints not taken because the previous write had not finished
  std::size_t lastBytes = 0;           // the size of the last universe written
};

/// Takes a checkpoint every _intervalTicks and writes it through a UniverseStore on one worker thread of its own. If the
/// previous write is still running when the next checkpoint is due, that checkpoint is skipped and counted, not queued:
/// a disk that cannot keep up loses checkpoints, never ticks. Nothing the worker does throws out of it; a failed or
/// throwing save is counted and its message kept in LastError. Tick, Checkpoint and Flush are called from one thread, the
/// tick thread; the statistics and the error can be read from it at any time. The store must outlive this.
class Checkpointer
{
public:
  /// Builds the record to write. Called on the tick thread, so it may read the server directly.
  using Capture = std::function<UniverseRecord()>;

  explicit Checkpointer(UniverseStore& _store, int _intervalTicks = CHECKPOINT_TICKS);

  /// Lets the worker finish what it has been handed, then stops it. Writes nothing new: Flush does that.
  ~Checkpointer() = default;

  Checkpointer(const Checkpointer&) = delete;
  Checkpointer& operator=(const Checkpointer&) = delete;
  Checkpointer(Checkpointer&&) = delete;
  Checkpointer& operator=(Checkpointer&&) = delete;

  /// After each server tick, with the server's tick count: on a multiple of the interval, Checkpoint. True when a record
  /// was handed to the worker.
  bool Tick(std::uint32_t _serverTick, const Capture& _capture);

  /// Checkpoints now. If the worker is still writing, skips and counts it without calling _capture. Otherwise _capture builds
  /// the record here and the worker encodes and saves it. True when a record was handed to the worker.
  bool Checkpoint(const Capture& _capture);

  /// Waits until the worker has finished, then encodes and saves _universe on this thread: the last checkpoint, on a clean
  /// exit. False when the save failed, LastError saying why.
  [[nodiscard]] bool Flush(const UniverseRecord& _universe);

  /// Waits until the worker has finished what it was handed, if anything, and writes nothing itself.
  void WaitForWorker();

  /// A copy of the figures so far.
  [[nodiscard]] CheckpointStatistics Statistics() const;

  /// The message of the most recent failed save; empty if none has failed.
  [[nodiscard]] std::string LastError() const;

private:
  /// The worker: waits for a record, writes it, and repeats until it is asked to stop with nothing left to write.
  void Work(const std::stop_token& _stop);
  /// Encodes and saves _universe on the calling thread and records how it went. Throws nothing: a failure that cannot even be
  /// recorded is still counted.
  bool Write(const UniverseRecord& _universe) noexcept;
  bool WriteOrThrow(const UniverseRecord& _universe);

  UniverseStore& m_store;
  std::uint32_t m_intervalTicks;
  mutable std::mutex m_mutex;
  std::condition_variable_any m_wake; // the worker waits on it for a record, or to stop
  std::condition_variable m_idle;     // Flush waits on it for the worker to finish
  std::optional<UniverseRecord> m_pending;
  bool m_busy = false; // from the hand-off until the worker has finished writing it
  CheckpointStatistics m_statistics;
  std::string m_lastError;
  std::atomic<std::uint64_t> m_unrecordedFailures = 0; // failures whose recording itself threw
  std::jthread m_worker; // last: started after everything it reads, and stopped and joined before any of it goes
};

} // namespace Game
