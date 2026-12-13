#include "pch.h"

#include "MeasureRun.h"

#include "CountingTransport.h"
#include "DroneRoutes.h"
#include "FlightServer.h"
#include "FlightTuning.h"
#include "LoopbackTransport.h"
#include "SimulatedSession.h"
#include "TickStatistics.h"

#include <chrono>
#include <fstream>
#include <iomanip>
#include <memory>
#include <ostream>
#include <sstream>
#include <string>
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
  "ships_sensed_per_snapshot,client_decode_p50_us";

} // namespace

std::optional<MeasureOptions> ParseMeasureArguments(std::span<const std::wstring_view> _arguments)
{
  const auto flag = std::ranges::find(_arguments, std::wstring_view(L"--measure"));
  if (flag == _arguments.end() || _arguments.end() - flag != 5)
  {
    return std::nullopt;
  }
  MeasureOptions options;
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
  if (_options.transport == MeasureTransport::Quic)
  {
    _out << "quic transport not built yet\n";
    return 2;
  }

  // The server as the executable builds it: the default snapshot interval and the four drones.
  FlightServer server;
  for (const auto& route : DRONE_ROUTES)
  {
    server.AddDrone(route);
  }

  // Every session on its own loopback pair, with the server's end counted. The server owns that end, so these pointers
  // are read only while every session is still connected: a closed connection is removed from the server.
  const Neuron::WorldRect areaWorld = AreaWorld(_options.layout);
  std::uint64_t arrivalState = ARRIVAL_SEED;
  std::vector<Neuron::CountingTransport*> serverEnds;
  std::vector<std::unique_ptr<SimulatedSession>> sessions;
  for (int index = 0; index < _options.sessions; ++index)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    auto counted = std::make_unique<Neuron::CountingTransport>(std::move(pair.server));
    serverEnds.push_back(counted.get());
    const float x = areaWorld.minX + NextUnit(arrivalState) * (areaWorld.maxX - areaWorld.minX);
    const float y = areaWorld.minY + NextUnit(arrivalState) * (areaWorld.maxY - areaWorld.minY);
    server.Connect(std::move(counted), {x, y}, SessionFaction(_options.layout, index));
    sessions.push_back(
      std::make_unique<SimulatedSession>(std::move(pair.client), PILOT_SEED_BASE + static_cast<std::uint64_t>(index), areaWorld));
  }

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
  for (int tick = 0; tick < WARM_UP_TICKS + measuredTicks; ++tick)
  {
    if (tick == WARM_UP_TICKS)
    {
      bytesBefore = serverBytesSent();
      for (const auto& session : sessions)
      {
        session->ResetStatistics();
      }
    }
    for (const auto& session : sessions)
    {
      session->Tick();
    }
    const auto start = std::chrono::steady_clock::now();
    server.Tick();
    const auto stop = std::chrono::steady_clock::now();
    if (tick >= WARM_UP_TICKS)
    {
      tickNs.Add(std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count());
    }
    if (!allConnected())
    {
      _out << "measure failed: a session was disconnected or received a malformed snapshot, at tick " << tick << "\n";
      return 1;
    }
  }
  const std::uint64_t snapshotBytes = serverBytesSent() - bytesBefore;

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

  const std::string_view layout = LayoutName(_options.layout);
  const std::string_view transport = TransportName(_options.transport);
  _out << "sessions=" << _options.sessions << " layout=" << layout << " transport=" << transport << " ticks=" << measuredTicks
       << " tick_p50_us=" << Fixed(tickP50Us, 1) << " tick_p99_us=" << Fixed(tickP99Us, 1)
       << " ticks_per_16.7ms_at_p99=" << Fixed(ticksPerFramePerP99, 1)
       << " snapshot_bytes_per_session_per_s=" << Fixed(bytesPerSessionPerSecond, 0)
       << " ships_sensed_per_snapshot=" << Fixed(meanSensed, 1) << " client_decode_p50_us=" << Fixed(decodeP50Us, 1) << "\n";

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
      << Fixed(meanSensed, 1) << "," << Fixed(decodeP50Us, 1) << "\n";
  return csv.good() ? 0 : 1;
}

} // namespace Game
