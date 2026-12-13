#include "pch.h"

#include "Checkpointer.h"

#include <algorithm>
#include <chrono>
#include <exception>
#include <utility>

namespace Game
{

namespace
{

[[nodiscard]] std::int64_t NanosecondsBetween(std::chrono::steady_clock::time_point _start, std::chrono::steady_clock::time_point _stop)
{
  return std::chrono::duration_cast<std::chrono::nanoseconds>(_stop - _start).count();
}

} // namespace

Checkpointer::Checkpointer(UniverseStore& _store, int _intervalTicks)
  : m_store(_store),
    m_intervalTicks(static_cast<std::uint32_t>(std::max(1, _intervalTicks))),
    m_worker([this](const std::stop_token& _stop) { Work(_stop); })
{
}

bool Checkpointer::Tick(std::uint32_t _serverTick, const Capture& _capture)
{
  return _serverTick % m_intervalTicks == 0 && Checkpoint(_capture);
}

bool Checkpointer::Checkpoint(const Capture& _capture)
{
  const auto start = std::chrono::steady_clock::now();
  {
    const std::scoped_lock lock(m_mutex);
    if (m_busy)
    {
      ++m_statistics.skipped;
      return false;
    }
  }
  // Only this thread hands records over, so the worker cannot become busy while the record is built outside the lock.
  UniverseRecord universe = _capture();
  {
    const std::scoped_lock lock(m_mutex);
    m_pending = std::move(universe);
    m_busy = true;
    m_statistics.tickThreadNs.Add(NanosecondsBetween(start, std::chrono::steady_clock::now()));
  }
  m_wake.notify_one();
  return true;
}

bool Checkpointer::Flush(const UniverseRecord& _universe)
{
  WaitForWorker();
  return Write(_universe);
}

void Checkpointer::WaitForWorker()
{
  std::unique_lock lock(m_mutex);
  m_idle.wait(lock, [this] { return !m_busy; });
}

CheckpointStatistics Checkpointer::Statistics() const
{
  const std::scoped_lock lock(m_mutex);
  CheckpointStatistics statistics = m_statistics;
  statistics.failed += m_unrecordedFailures.load();
  return statistics;
}

std::string Checkpointer::LastError() const
{
  const std::scoped_lock lock(m_mutex);
  if (m_lastError.empty() && m_unrecordedFailures.load() > 0)
  {
    return "a checkpoint failed, and so did keeping its message";
  }
  return m_lastError;
}

void Checkpointer::Work(const std::stop_token& _stop)
{
  std::unique_lock lock(m_mutex);
  // A stop with a record still waiting writes it first: the destructor never drops a checkpoint it was handed.
  while (m_wake.wait(lock, _stop, [this] { return m_pending.has_value(); }))
  {
    if (!m_pending.has_value())
    {
      continue;
    }
    const UniverseRecord universe = std::move(*m_pending);
    m_pending.reset();
    lock.unlock();
    static_cast<void>(Write(universe));
    lock.lock();
    m_busy = false;
    m_idle.notify_all();
  }
}

bool Checkpointer::Write(const UniverseRecord& _universe) noexcept
{
  try
  {
    return WriteOrThrow(_universe);
  }
  catch (...)
  {
    m_unrecordedFailures.fetch_add(1);
    return false;
  }
}

bool Checkpointer::WriteOrThrow(const UniverseRecord& _universe)
{
  std::string error;
  bool saved = false;
  std::size_t bytes = 0;
  const auto start = std::chrono::steady_clock::now();
  auto encoded = start;
  auto stop = start;
  try
  {
    const std::vector<std::byte> universe = EncodeUniverse(_universe);
    encoded = std::chrono::steady_clock::now();
    bytes = universe.size();
    saved = m_store.Save(universe, error);
    stop = std::chrono::steady_clock::now();
  }
  catch (const std::exception& thrown)
  {
    error = std::string("the save threw: ") + thrown.what();
  }
  catch (...)
  {
    error = "the save threw something that is not an exception";
  }

  const std::scoped_lock lock(m_mutex);
  if (!saved)
  {
    ++m_statistics.failed;
    m_lastError = error.empty() ? "the store refused the save without saying why" : error;
    return false;
  }
  ++m_statistics.written;
  m_statistics.lastBytes = bytes;
  m_statistics.encodeNs.Add(NanosecondsBetween(start, encoded));
  m_statistics.saveNs.Add(NanosecondsBetween(encoded, stop));
  m_statistics.workerNs.Add(NanosecondsBetween(start, stop));
  return true;
}

} // namespace Game
