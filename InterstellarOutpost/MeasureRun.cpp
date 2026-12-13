#include "pch.h"

#include "MeasureRun.h"

#include "Checkpointer.h"
#include "CountingTransport.h"
#include "DroneRoutes.h"
#include "FlightServer.h"
#include "FlightTuning.h"
#include "LoopbackTransport.h"
#include "QuicApi.h"
#include "QuicClientTransport.h"
#include "QuicListener.h"
#include "QuicServerApi.h"
#include "SimulatedSession.h"
#include "TickStatistics.h"
#include "UniverseStore.h"

#include <chrono>
#include <cstddef>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <memory>
#include <ostream>
#include <span>
#include <sstream>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

namespace Game
{

namespace
{

constexpr int WARM_UP_TICKS = 600;
constexpr int MAX_SESSIONS = 100000;
constexpr int MAX_SECONDS = 86400;

/// Session i's pilot is seeded PILOT_SEED_BASE + i; the arrival points all come from one generator.
constexpr std::uint64_t PILOT_SEED_BASE = 0x5EED0003u;
constexpr std::uint64_t ARRIVAL_SEED = 0x5EED0100u;

// Both areas lie west of the station field (x from 0 to 48) and its safe zone (x from 25), and clear of every drone route.
constexpr float CLUSTERED_SIDE_TILES = 32.0f;
constexpr Neuron::WorldVector CLUSTERED_CENTER_WORLD{-30.0f, 24.0f};
constexpr float SPREAD_SIDE_TILES = 256.0f;
constexpr Neuron::WorldVector SPREAD_CENTER_WORLD{-160.0f, 24.0f};

/// Spread deals its sessions round-robin to this many player factions, as the design has eight faction colors and allies, who
/// share their sensors, are ships of one faction. Clustered keeps every session in PLAYER_FACTION: one side, one fight, the
/// worst case.
constexpr int SPREAD_FACTION_COUNT = 8;

/// What a frame is, for the figure of how many server ticks fit in one at the 99th percentile.
constexpr double FRAME_MICROSECONDS = 16667.0;

/// How long the listener is given to hand over a connection whose client has finished its handshake. On 127.0.0.1 it
/// takes milliseconds; the bound turns a hang into a failed run.
constexpr std::chrono::seconds ACCEPT_LIMIT{10};

/// The QUIC side of a measurement over QUIC: the server's listener on 127.0.0.1 and the client side the sessions connect
/// with, pinned to the server's certificate (ADR-019). Made before the server and the sessions, and destroyed after them,
/// so that MsQuic outlives every connection.
struct QuicLink
{
  std::shared_ptr<Neuron::QuicServerApi> serverApi;
  std::unique_ptr<Neuron::QuicListener> listener;
  std::shared_ptr<Neuron::QuicApi> clientApi;
  std::vector<std::byte> pinnedCertificate;
};

[[nodiscard]] bool OpenQuic(QuicLink& _outLink, std::string& _outError)
{
  _outLink.serverApi = Neuron::QuicServerApi::Open(_outError);
  if (_outLink.serverApi == nullptr)
  {
    return false;
  }
  _outLink.listener = Neuron::QuicListener::Start(_outLink.serverApi, 0, _outError);
  if (_outLink.listener == nullptr)
  {
    return false;
  }
  _outLink.clientApi = Neuron::QuicApi::Open(_outError);
  if (_outLink.clientApi == nullptr)
  {
    return false;
  }
  const std::span<const std::byte> certificate = _outLink.serverApi->CertificateDer();
  _outLink.pinnedCertificate.assign(certificate.begin(), certificate.end());
  return true;
}

/// One session's connection over QUIC: the client connects, and the listener hands the server's end over. Connections are
/// made one at a time, so the end the listener hands over is this client's.
[[nodiscard]] bool ConnectQuic(QuicLink& _link, std::unique_ptr<Neuron::Transport>& _outServerEnd,
                               std::unique_ptr<Neuron::Transport>& _outClientEnd, std::string& _outError)
{
  _outClientEnd = Neuron::QuicClientTransport::Connect(_link.clientApi, _link.listener->Port(), _link.pinnedCertificate, _outError);
  if (_outClientEnd == nullptr)
  {
    return false;
  }
  const auto deadline = std::chrono::steady_clock::now() + ACCEPT_LIMIT;
  while (!_link.listener->Accept(_outServerEnd))
  {
    if (std::chrono::steady_clock::now() > deadline)
    {
      _outError = "the listener did not hand the connection over";
      return false;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  return true;
}

/// The CPU time this process has used so far, every thread together, user and kernel, in nanoseconds.
[[nodiscard]] std::int64_t ProcessCpuNs() noexcept
{
#if defined(_WIN32)
  FILETIME creation{};
  FILETIME exited{};
  FILETIME kernel{};
  FILETIME user{};
  if (!GetProcessTimes(GetCurrentProcess(), &creation, &exited, &kernel, &user))
  {
    return 0;
  }
  const auto hundredsOfNs = [](const FILETIME& _time)
  { return static_cast<std::int64_t>((static_cast<std::uint64_t>(_time.dwHighDateTime) << 32) | _time.dwLowDateTime); };
  return (hundredsOfNs(kernel) + hundredsOfNs(user)) * 100;
#else
  // Outside Windows std::clock is the process's CPU time over all its threads (POSIX). MSVC's is wall time, which is why
  // Windows asks GetProcessTimes instead.
  return static_cast<std::int64_t>(static_cast<double>(std::clock()) * 1e9 / static_cast<double>(CLOCKS_PER_SEC));
#endif
}

[[nodiscard]] Neuron::WorldRect AreaWorld(MeasureLayout _layout) noexcept
{
  const float sideTiles = _layout == MeasureLayout::Clustered ? CLUSTERED_SIDE_TILES : SPREAD_SIDE_TILES;
  const Neuron::WorldVector centerWorld = _layout == MeasureLayout::Clustered ? CLUSTERED_CENTER_WORLD : SPREAD_CENTER_WORLD;
  const float halfTiles = sideTiles * 0.5f;
  return {centerWorld.x - halfTiles, centerWorld.y - halfTiles, centerWorld.x + halfTiles, centerWorld.y + halfTiles};
}

/// The faction of session _index: PLAYER_FACTION, then the values 2 to 8. Never ENEMY_FACTION (1): that is the drones' side, and
/// a pilot in it would share the drones' sensors and fly as one of them.
[[nodiscard]] Faction SessionFaction(MeasureLayout _layout, int _index) noexcept
{
  if (_layout == MeasureLayout::Clustered)
  {
    return PLAYER_FACTION;
  }
  const int slot = _index % SPREAD_FACTION_COUNT;
  return slot == 0 ? PLAYER_FACTION : static_cast<Faction>(slot + 1);
}

[[nodiscard]] std::string_view LayoutName(MeasureLayout _layout) noexcept
{
  return _layout == MeasureLayout::Clustered ? "clustered" : "spread";
}

[[nodiscard]] std::string_view TransportName(MeasureTransport _transport) noexcept
{
  return _transport == MeasureTransport::Loopback ? "loopback" : "quic";
}

/// SplitMix64, for the arrival points: a fixed, portable sequence for a given seed.
[[nodiscard]] std::uint64_t NextRandom(std::uint64_t& _state) noexcept
{
  _state += 0x9E3779B97F4A7C15ULL;
  std::uint64_t z = _state;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}

[[nodiscard]] float NextUnit(std::uint64_t& _state) noexcept
{
  return static_cast<float>(NextRandom(_state) >> 40) / 16777216.0f;
}

/// A whole number from 1 to _max, in digits alone.
[[nodiscard]] bool ParseCount(std::wstring_view _text, int _max, int& _outValue) noexcept
{
  if (_text.empty())
  {
    return false;
  }
  long long value = 0;
  for (const wchar_t digit : _text)
  {
    if (digit < L'0' || digit > L'9')
    {
      return false;
    }
    value = value * 10 + (digit - L'0');
    if (value > _max)
    {
      return false;
    }
  }
  if (value < 1)
  {
    return false;
  }
  _outValue = static_cast<int>(value);
  return true;
}

[[nodiscard]] std::string Fixed(double _value, int _decimals)
{
  std::ostringstream text;
  text << std::fixed << std::setprecision(_decimals) << _value;
  return text.str();
}

constexpr std::string_view CSV_HEADER =
  "sessions,layout,transport,ticks,tick_p50_us,tick_p99_us,ticks_per_16_7ms_at_p99,snapshot_bytes_per_session_per_s,"
  "ships_sensed_per_snapshot,client_decode_p50_us,server_cpu_percent_of_core,checkpoint_tick_p50_us,checkpoint_tick_p99_us,"
  "checkpoint_encode_p50_ms,checkpoint_write_p50_ms,checkpoint_write_p99_ms,checkpoint_bytes,checkpoints_skipped,miners";

/// Sends every session's Miners to mine, spread over the belt: session _index's two Miners both go to the rock at _index modulo
/// the rock count, in the order the rocks entered the belt as it stands when the order is given. The belt comes from its fixed
/// seed and the orders from the tick the sessions are in the sector, so a run's orders are the same every time. Called each tick
/// until every session's Miners have their order; true then.
[[nodiscard]] bool OrderMinersToMine(FlightServer& _server, std::span<const PlayerId> _playerIds)
{
  const std::vector<Rock>& rocks = _server.Belt().Rocks();
  if (rocks.empty())
  {
    return false;
  }
  bool allOrdered = true;
  for (std::size_t index = 0; index < _playerIds.size(); ++index)
  {
    const RockId rockId = rocks[index % rocks.size()].id;
    const std::vector<EntityId> minerIds = _server.MinerShips(_playerIds[index]);
    allOrdered = allOrdered && !minerIds.empty();
    for (const EntityId minerId : minerIds)
    {
      static_cast<void>(_server.OrderMiner(_playerIds[index], minerId, MineOrder{rockId}));
    }
  }
  return allOrdered;
}

/// A folder of its own under the system's temporary folder for the run's universe file, removed with everything in it when
/// the run ends, however it ends.
class MeasureFolder
{
public:
  MeasureFolder()
    : m_path(std::filesystem::temp_directory_path() /
             ("InterstellarOutpost-measure-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())))
  {
    std::error_code error;
    std::filesystem::create_directories(m_path, error);
    m_made = !error;
  }

  MeasureFolder(const MeasureFolder&) = delete;
  MeasureFolder& operator=(const MeasureFolder&) = delete;
  MeasureFolder(MeasureFolder&&) = delete;
  MeasureFolder& operator=(MeasureFolder&&) = delete;

  ~MeasureFolder()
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

  [[nodiscard]] bool IsMade() const noexcept
  {
    return m_made;
  }

private:
  std::filesystem::path m_path;
  bool m_made = false;
};

} // namespace

std::optional<MeasureOptions> ParseMeasureArguments(std::span<const std::wstring_view> _arguments)
{
  const auto flag = std::ranges::find(_arguments, std::wstring_view(L"--measure"));
  if (flag == _arguments.end() || (_arguments.end() - flag != 5 && _arguments.end() - flag != 6))
  {
    return std::nullopt;
  }
  MeasureOptions options;
  if (_arguments.end() - flag == 6)
  {
    if (flag[5] != L"mining")
    {
      return std::nullopt;
    }
    options.mining = true;
  }
  if (!ParseCount(flag[1], MAX_SESSIONS, options.sessions) || !ParseCount(flag[4], MAX_SECONDS, options.seconds))
  {
    return std::nullopt;
  }
  if (flag[2] == L"clustered")
  {
    options.layout = MeasureLayout::Clustered;
  }
  else if (flag[2] == L"spread")
  {
    options.layout = MeasureLayout::Spread;
  }
  else
  {
    return std::nullopt;
  }
  if (flag[3] == L"loopback")
  {
    options.transport = MeasureTransport::Loopback;
  }
  else if (flag[3] == L"quic")
  {
    options.transport = MeasureTransport::Quic;
  }
  else
  {
    return std::nullopt;
  }
  return options;
}

int RunMeasurement(const MeasureOptions& _options, std::ostream& _out, const std::filesystem::path& _csvPath)
{
  // Over QUIC, MsQuic and the listener come first, so that they are destroyed after every connection.
  const bool overQuic = _options.transport == MeasureTransport::Quic;
  QuicLink quic;
  std::string error;
  if (overQuic && !OpenQuic(quic, error))
  {
    _out << "measure failed: QUIC could not start: " << error << "\n";
    return 2;
  }

  // The server as the executable builds it: the default snapshot interval and the four drones, and its checkpoints, written
  // to a file at the play build's cadence. The folder outlives the store, which outlives the checkpointer.
  FlightServer server;
  for (const auto& route : DRONE_ROUTES)
  {
    server.AddDrone(route);
  }
  const MeasureFolder saveFolder;
  if (!saveFolder.IsMade())
  {
    _out << "measure failed: the folder for the checkpoints could not be made\n";
    return 2;
  }
  FileUniverseStore universeStore(saveFolder.Path() / "Universe.dat");
  Checkpointer checkpointer(universeStore);
  const Checkpointer::Capture captureWorld = [&server] { return server.Capture(); };

  // Every session on its own connection, a loopback pair or QUIC on 127.0.0.1, with the server's end counted. The server
  // owns that end, so these pointers are read only while every session is still connected: a closed connection is removed
  // from the server.
  const Neuron::WorldRect areaWorld = AreaWorld(_options.layout);
  std::uint64_t arrivalState = ARRIVAL_SEED;
  std::vector<Neuron::CountingTransport*> serverEnds;
  std::vector<std::unique_ptr<SimulatedSession>> sessions;
  std::vector<PlayerId> playerIds;
  for (int index = 0; index < _options.sessions; ++index)
  {
    std::unique_ptr<Neuron::Transport> serverEnd;
    std::unique_ptr<Neuron::Transport> clientEnd;
    if (overQuic)
    {
      if (!ConnectQuic(quic, serverEnd, clientEnd, error))
      {
        _out << "measure failed: session " << index << " could not connect over QUIC: " << error << "\n";
        return 2;
      }
    }
    else
    {
      Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
      serverEnd = std::move(pair.server);
      clientEnd = std::move(pair.client);
    }
    auto counted = std::make_unique<Neuron::CountingTransport>(std::move(serverEnd));
    serverEnds.push_back(counted.get());
    const float x = areaWorld.minX + NextUnit(arrivalState) * (areaWorld.maxX - areaWorld.minX);
    const float y = areaWorld.minY + NextUnit(arrivalState) * (areaWorld.maxY - areaWorld.minY);
    server.Connect(std::move(counted), {x, y}, SessionFaction(_options.layout, index));
    const std::uint64_t pilotSeed = PILOT_SEED_BASE + static_cast<std::uint64_t>(index);
    sessions.push_back(std::make_unique<SimulatedSession>(std::move(clientEnd), pilotSeed, areaWorld));
    playerIds.push_back(SimulatedSession::SessionPlayerId(pilotSeed));
  }
  bool minersOrdered = !_options.mining;

  const auto allConnected = [&sessions]
  { return std::ranges::all_of(sessions, [](const std::unique_ptr<SimulatedSession>& _session) { return _session->IsConnected(); }); };
  const auto serverBytesSent = [&serverEnds]
  {
    std::uint64_t bytes = 0;
    for (const Neuron::CountingTransport* serverEnd : serverEnds)
    {
      bytes += serverEnd->BytesSent();
    }
    return bytes;
  };

  const int measuredTicks = _options.seconds * TICKS_PER_SECOND;
  Neuron::TickStatistics tickNs;
  std::uint64_t bytesBefore = 0;
  // Over the measured ticks: the process's CPU time, and the time the game thread spent in the sessions' ticks, which is
  // client work and is taken out of the process's to leave the server's (ADR-016, ADR-019).
  std::int64_t processCpuBeforeNs = 0;
  std::int64_t sessionsNs = 0;
  // Over QUIC the loop keeps to 60 ticks a second of wall time. Unpaced, it runs many times faster than the stack delivers,
  // so the sessions would fly by snapshots seconds old and the load would not be a fight's. A tick that starts late is not
  // waited for: the loop catches up, as a server behind its clock would.
  const auto loopStart = std::chrono::steady_clock::now();
  for (int tick = 0; tick < WARM_UP_TICKS + measuredTicks; ++tick)
  {
    if (overQuic)
    {
      std::this_thread::sleep_until(loopStart + std::chrono::nanoseconds(std::int64_t{tick} * 1'000'000'000 / TICKS_PER_SECOND));
    }
    if (tick == WARM_UP_TICKS)
    {
      bytesBefore = serverBytesSent();
      for (const auto& session : sessions)
      {
        session->ResetStatistics();
      }
      processCpuBeforeNs = ProcessCpuNs();
    }
    const auto sessionsStart = std::chrono::steady_clock::now();
    for (const auto& session : sessions)
    {
      session->Tick();
    }
    const auto start = std::chrono::steady_clock::now();
    if (tick >= WARM_UP_TICKS)
    {
      sessionsNs += std::chrono::duration_cast<std::chrono::nanoseconds>(start - sessionsStart).count();
    }
    server.Tick();
    const auto stop = std::chrono::steady_clock::now();
    if (!minersOrdered)
    {
      minersOrdered = OrderMinersToMine(server, playerIds);
    }
    if (tick >= WARM_UP_TICKS)
    {
      tickNs.Add(std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count());
      // Timed by the checkpointer itself, and kept out of the tick's figures so they compare with the runs before it.
      checkpointer.Tick(server.CurrentTick(), captureWorld);
    }
    if (!allConnected())
    {
      _out << "measure failed: a session was disconnected or received a malformed snapshot, at tick " << tick << "\n";
      return 1;
    }
  }
  const std::uint64_t snapshotBytes = serverBytesSent() - bytesBefore;
  const std::int64_t processCpuNs = ProcessCpuNs() - processCpuBeforeNs;
  checkpointer.WaitForWorker();
  const CheckpointStatistics checkpoints = checkpointer.Statistics();
  if (checkpoints.failed > 0)
  {
    _out << "measure failed: a checkpoint could not be written: " << checkpointer.LastError() << "\n";
    return 1;
  }

  Neuron::TickStatistics decodeNs;
  std::uint64_t snapshots = 0;
  std::uint64_t shipsSensed = 0;
  for (const auto& session : sessions)
  {
    for (const std::int64_t sample : session->DecodeStatisticsNs().Samples())
    {
      decodeNs.Add(sample);
    }
    snapshots += session->SnapshotsReceived();
    shipsSensed += session->ShipsSensedTotal();
  }

  const double tickP50Us = tickNs.Median() / 1000.0;
  const double tickP99Us = static_cast<double>(tickNs.Percentile99()) / 1000.0;
  const double ticksPerFramePerP99 = tickP99Us > 0.0 ? FRAME_MICROSECONDS / tickP99Us : 0.0;
  const double bytesPerSessionPerSecond =
    static_cast<double>(snapshotBytes) / static_cast<double>(_options.sessions) / static_cast<double>(_options.seconds);
  const double meanSensed = snapshots == 0 ? 0.0 : static_cast<double>(shipsSensed) / static_cast<double>(snapshots);
  const double decodeP50Us = decodeNs.Median() / 1000.0;
  // The server's CPU per simulated second, as a share of one core: what it would need to keep up at 60 Hz. Everything the
  // process did but the sessions' ticks is counted as the server's, MsQuic's threads included, so over QUIC this is an upper
  // bound (ADR-019). Empty for the loopback, where no other thread works and the tick figures already say it.
  const double serverCpuSeconds = static_cast<double>(std::max<std::int64_t>(processCpuNs - sessionsNs, 0)) / 1e9;
  const std::string serverCpuPercent = overQuic ? Fixed(serverCpuSeconds / static_cast<double>(_options.seconds) * 100.0, 1) : "";
  // The checkpoints (ADR-022): what the tick thread paid to copy the universe and hand it over, what the worker took to encode it
  // and to encode, write, flush and rename it, the size of the last one, and how many were skipped behind a write.
  const double checkpointTickP50Us = checkpoints.tickThreadNs.Median() / 1000.0;
  const double checkpointTickP99Us = static_cast<double>(checkpoints.tickThreadNs.Percentile99()) / 1000.0;
  const double checkpointEncodeP50Ms = checkpoints.encodeNs.Median() / 1e6;
  const double checkpointWriteP50Ms = checkpoints.workerNs.Median() / 1e6;
  const double checkpointWriteP99Ms = static_cast<double>(checkpoints.workerNs.Percentile99()) / 1e6;

  const std::string_view layout = LayoutName(_options.layout);
  const std::string_view transport = TransportName(_options.transport);
  const std::string_view miners = _options.mining ? "mining" : "docked";
  _out << "sessions=" << _options.sessions << " layout=" << layout << " transport=" << transport << " ticks=" << measuredTicks
       << " tick_p50_us=" << Fixed(tickP50Us, 1) << " tick_p99_us=" << Fixed(tickP99Us, 1)
       << " ticks_per_16.7ms_at_p99=" << Fixed(ticksPerFramePerP99, 1)
       << " snapshot_bytes_per_session_per_s=" << Fixed(bytesPerSessionPerSecond, 0)
       << " ships_sensed_per_snapshot=" << Fixed(meanSensed, 1) << " client_decode_p50_us=" << Fixed(decodeP50Us, 1)
       << " server_cpu_percent_of_core=" << serverCpuPercent << " checkpoint_tick_p50_us=" << Fixed(checkpointTickP50Us, 1)
       << " checkpoint_tick_p99_us=" << Fixed(checkpointTickP99Us, 1) << " checkpoint_encode_p50_ms=" << Fixed(checkpointEncodeP50Ms, 3)
       << " checkpoint_write_p50_ms=" << Fixed(checkpointWriteP50Ms, 3) << " checkpoint_write_p99_ms=" << Fixed(checkpointWriteP99Ms, 3)
       << " checkpoint_bytes=" << checkpoints.lastBytes << " checkpoints_skipped=" << checkpoints.skipped << " miners=" << miners << "\n";

  const bool newFile = !std::filesystem::exists(_csvPath);
  std::ofstream csv(_csvPath, std::ios::app);
  if (!csv)
  {
    _out << "measure failed: could not write " << _csvPath.string() << "\n";
    return 1;
  }
  if (newFile)
  {
    csv << CSV_HEADER << "\n";
  }
  csv << _options.sessions << "," << layout << "," << transport << "," << measuredTicks << "," << Fixed(tickP50Us, 1) << ","
      << Fixed(tickP99Us, 1) << "," << Fixed(ticksPerFramePerP99, 1) << "," << Fixed(bytesPerSessionPerSecond, 0) << ","
      << Fixed(meanSensed, 1) << "," << Fixed(decodeP50Us, 1) << "," << serverCpuPercent << "," << Fixed(checkpointTickP50Us, 1) << ","
      << Fixed(checkpointTickP99Us, 1) << "," << Fixed(checkpointEncodeP50Ms, 3) << "," << Fixed(checkpointWriteP50Ms, 3) << ","
      << Fixed(checkpointWriteP99Ms, 3) << "," << checkpoints.lastBytes << "," << checkpoints.skipped << "," << miners << "\n";
  return csv.good() ? 0 : 1;
}

} // namespace Game
