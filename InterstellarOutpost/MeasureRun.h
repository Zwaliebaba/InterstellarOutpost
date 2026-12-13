// The headless measurement run behind `--measure`: simulated sessions against the flight server (Design/MVP-Network.md §2).
#pragma once

#include <filesystem>
#include <iosfwd>
#include <optional>
#include <span>
#include <string_view>

namespace Game
{

/// Where the sessions arrive and fly.
enum class MeasureLayout
{
  Clustered, // a 32 x 32 tile square: one fight with everyone in it
  Spread     // a 256 x 256 tile square, the sessions dealt round-robin to eight factions: a busy sector
};

/// What carries the snapshots.
enum class MeasureTransport
{
  Loopback,
  Quic
};

struct MeasureOptions
{
  int sessions = 0;
  MeasureLayout layout = MeasureLayout::Clustered;
  MeasureTransport transport = MeasureTransport::Loopback;
  int seconds = 0;     // of simulated time, measured after the warm-up
  bool mining = false; // every session's Miners are sent to mine; without it they wait at the dock (ADR-024)
};

/// The usage line, for when the arguments are wrong.
inline constexpr std::string_view MEASURE_USAGE =
  "usage: InterstellarOutpost --measure <sessions> <clustered|spread> <loopback|quic> <seconds> [mining]";

/// Reads `--measure <sessions> <clustered|spread> <loopback|quic> <seconds> [mining]` from the command line arguments after
/// the program name. Nothing when there is no `--measure`, or when what follows is not a whole, positive session count and
/// seconds, a layout and a transport, then `mining` or nothing, or is followed by anything more.
[[nodiscard]] std::optional<MeasureOptions> ParseMeasureArguments(std::span<const std::wstring_view> _arguments);

/// Runs the server's tick with _options.sessions simulated sessions connected, for 600 ticks of warm-up and then
/// _options.seconds of simulated time: as fast as it will go over the loopback, ignoring the wall clock, and at 60 ticks a
/// second of wall time over QUIC, whose delivery takes real time. Writes one line of figures to _out and
/// appends the same to _csvPath, after a header line if the file is new. Over QUIC each session has its own connection to a
/// listener on 127.0.0.1, pinned to the server's certificate, and the line adds the server's CPU as a share of one core.
/// Every session says Hello with SimulatedSession's id for its seed, and has its two Miners, docked; with _options.mining,
/// both are given a MineOrder as soon as every session is in the sector, session i's for the belt's rock i modulo the rock
/// count, so the sessions are spread over the belt, and work it from then on, the warm-up included. Over the measured ticks
/// the server is checkpointed as the
/// play build does it, every CHECKPOINT_TICKS, to a file in a fresh folder under the system's temporary folder that is removed
/// at the end, and the line adds the checkpoints' cost on the tick thread and on the worker, their size and how many were
/// skipped (ADR-022). Returns 0, 1 when a session disconnected or got a malformed snapshot, a checkpoint could not be
/// written or the figures could not be written, and 2 when the transport or the checkpoints' folder could not be set up.
[[nodiscard]] int RunMeasurement(const MeasureOptions& _options, std::ostream& _out, const std::filesystem::path& _csvPath);

} // namespace Game
