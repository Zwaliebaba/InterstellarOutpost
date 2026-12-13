// F9's shot diagnostics, for Debug builds (Design/MVP-Combat.md §6): the server's hitboxes outlined where it tests the player's
// shots against them, a marker where each of the player's own shots really ended, and how many ended which way. A debugging
// tool, not a design.
#pragma once

#include "AsteroidBelt.h"
#include "FlightProtocol.h"
#include "IsoProjection.h"
#include "OverlayBatch.h"
#include "ViewLayout.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace Game
{

/// How long a shot's end marker shows, on the render clock.
inline constexpr std::uint64_t SHOT_END_MARKER_MS = 2000;

/// A marker's side in art pixels at the standard level, whatever the zoom, so it stays visible zoomed out.
inline constexpr int SHOT_END_MARKER_ART_PIXELS = 3;

/// The most rectangles the diagnostics lay in a frame's overlay: half of MAX_OVERLAYS_PER_FRAME, so the HUD drawn after them
/// always has room.
inline constexpr std::size_t SHOT_DIAGNOSTICS_MAX_RECTS = 4096;

// The colours, from VGA's default 256 (mode 13h), whose first 16 are EGA's; none of them a hull step (HULL_RAMP).
inline constexpr std::uint32_t SHIP_HITBOX_BGRA = 0xFFFFFF55u;      // #ffff55 yellow: a ship's hull box
inline constexpr std::uint32_t ROCK_HITBOX_BGRA = 0xFFFF55FFu;      // #ff55ff magenta: a rock's circle
inline constexpr std::uint32_t SHOT_HIT_SHIP_BGRA = 0xFF55FF55u;    // #55ff55 green: ended on a ship, Hull or Shield
inline constexpr std::uint32_t SHOT_HIT_ROCK_BGRA = 0xFFFF7D00u;    // #ff7d00 orange: ended on a rock
inline constexpr std::uint32_t SHOT_HIT_STATION_BGRA = 0xFF55FFFFu; // #55ffff cyan: ended on a station
inline constexpr std::uint32_t SHOT_EXPIRED_BGRA = 0xFFFF5555u;     // #ff5555 red: flew its range and expired

/// The colour of a marker for a shot that ended for _reason.
[[nodiscard]] std::uint32_t ShotEndColorBgra(ShotEndReason _reason) noexcept;

/// The player's own shots since the diagnostics were last turned on: how many the server fired, and how each ended.
struct ShotCounts
{
  std::uint32_t fired = 0;
  std::uint32_t hull = 0;
  std::uint32_t shield = 0;
  std::uint32_t rock = 0;
  std::uint32_t station = 0;
  std::uint32_t expired = 0;
};

/// _counts as the window title shows them, in ASCII.
[[nodiscard]] std::string ShotCountsText(const ShotCounts& _counts);

/// A rock's collision circle.
struct HitCircle
{
  Neuron::WorldVector centerWorld;
  float radiusTiles = 0.0f;
};

/// What the server strikes shots against: each ship's hull box, its corners in order round it, where the server would test the
/// player's next shot against it (FlightServer::DebugShotHulls), and each rock's circle as it stands between two ticks.
struct ServerHitboxes
{
  std::vector<std::array<Neuron::WorldVector, 4>> shipsWorld;
  std::vector<HitCircle> rocks;
};

/// The circles of _rocks at _tick, as the server sweeps a shot against them (FirstRockEntry).
[[nodiscard]] std::vector<HitCircle> RockCircles(std::span<const Rock> _rocks, std::uint32_t _tick);

/// Where one of the own shots ended, as the server said, and when the client heard.
struct ShotEndMarker
{
  Neuron::WorldVector positionWorld;
  ShotEndReason reason = ShotEndReason::Expired;
  std::uint64_t startMs = 0; // on the render clock
};

/// The grid the outlines are drawn on, in window pixels: square cells one art pixel across at the standard level, lined up with
/// the view's art pixels there, and a window pixel across when an art pixel is smaller than two.
struct OutlineGrid
{
  Neuron::PixelPoint originPixels; // a cell's top-left corner, at or above and left of the window's
  int cellPixels = 1;
  int columns = 0; // enough cells to cover the window
  int rows = 0;
};

/// The grid for _layout.
[[nodiscard]] OutlineGrid OutlineGridFor(const Neuron::ViewLayout& _layout) noexcept;

/// The corners of _boundsWorld in order round it, as AppendQuadOutline takes them.
[[nodiscard]] std::array<Neuron::WorldVector, 4> RectCornersWorld(const Neuron::WorldRect& _boundsWorld) noexcept;

/// Appends the cells, as runs along a row, that outline the quadrilateral _cornersWorld projects to, its corners in order round
/// it and it convex, as a hull box is: the cells whose centres are inside it and next to one that is not, within the window.
/// _cameraTopLeftPixels as WorldToWindowPixels takes it.
void AppendQuadOutline(const Neuron::ViewLayout& _layout, Neuron::PixelPoint _cameraTopLeftPixels,
                       const std::array<Neuron::WorldVector, 4>& _cornersWorld, std::vector<Neuron::PixelRect>& _outRunsPixels);

/// Appends the runs that outline the diamond _boundsWorld projects to, in the same way.
void AppendSquareOutline(const Neuron::ViewLayout& _layout, Neuron::PixelPoint _cameraTopLeftPixels, const Neuron::WorldRect& _boundsWorld,
                         std::vector<Neuron::PixelRect>& _outRunsPixels);

/// Appends the runs that outline the ellipse _circle projects to, in the same way.
void AppendCircleOutline(const Neuron::ViewLayout& _layout, Neuron::PixelPoint _cameraTopLeftPixels, const HitCircle& _circle,
                         std::vector<Neuron::PixelRect>& _outRunsPixels);

/// The marker's square in the window, centred on where _positionWorld lands.
[[nodiscard]] Neuron::PixelRect ShotEndMarkerPixels(const Neuron::ViewLayout& _layout, Neuron::PixelPoint _cameraTopLeftPixels,
                                                    Neuron::WorldVector _positionWorld) noexcept;

/// The diagnostics' state. Off at the start; each time it is turned on, the counts and markers start from nothing. While off it
/// records nothing and draws nothing.
class ShotDiagnostics
{
public:
  [[nodiscard]] bool Shown() const noexcept
  {
    return m_shown;
  }

  /// Turns the diagnostics off, or on from nothing.
  void Toggle();

  /// The server's hitboxes now, handed over every frame while the diagnostics show.
  void SetServerHitboxes(ServerHitboxes _hitboxes);

  /// Reads _snapshot's shots: one fired by a ship in _ownShipIds, or by its ownShipId, is counted and followed, and when it
  /// ends, its reason is counted and a marker starts at _nowMs where it ended. A shot fired before the diagnostics were turned
  /// on is not counted, nor is its end; one whose end the snapshots never carry is forgotten once it would have expired.
  void Record(const SectorSnapshot& _snapshot, std::span<const EntityId> _ownShipIds, std::uint64_t _nowMs);

  [[nodiscard]] const ShotCounts& Counts() const noexcept
  {
    return m_counts;
  }

  /// The markers that have not yet shown for SHOT_END_MARKER_MS, oldest first, as of the last Build.
  [[nodiscard]] std::span<const ShotEndMarker> Markers() const noexcept
  {
    return m_markers;
  }

  /// Lays this frame's diagnostics into _outOverlay at _layout and _cameraTopLeftPixels: the ships' hull boxes, then the rocks'
  /// circles, then the markers, at most SHOT_DIAGNOSTICS_MAX_RECTS rectangles. Drops the markers older than SHOT_END_MARKER_MS
  /// at _nowMs first.
  void Build(const Neuron::ViewLayout& _layout, Neuron::PixelPoint _cameraTopLeftPixels, std::uint64_t _nowMs,
             Neuron::OverlayBatch& _outOverlay);

private:
  /// An own shot the server fired, followed until it ends.
  struct OpenShot
  {
    std::uint32_t shotId = 0;
    std::uint32_t tick = 0; // the server's tick it was fired in
  };

  bool m_shown = false;
  ShotCounts m_counts;
  std::vector<OpenShot> m_openShots;
  std::vector<ShotEndMarker> m_markers;
  ServerHitboxes m_hitboxes;
};

} // namespace Game
