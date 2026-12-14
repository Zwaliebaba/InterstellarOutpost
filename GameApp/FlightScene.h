// The player's Frigate among the stations, the other ships their sensors reach, and every laser shot. The own ship and its
// shots are flown ahead of the server; everything else is drawn a little in the past (Design/MVP-Combat.md §5, ADR-013).
// The mouse picks from what the last frame drew: it selects the player's Miners and orders them (MVP-Mining.md §5, ADR-029).
#pragma once

#include "Camera.h"
#include "FlightProtocol.h"
#include "FootprintSlice.h"
#include "GlyphAtlas.h"
#include "Hud.h"
#include "Mouse.h"
#include "Picking.h"
#include "PredictedShot.h"
#include "RockView.h"
#include "Selection.h"
#include "ShipEffects.h"
#include "ShipEngineAnimation.h"
#include "ShipPrediction.h"
#include "ShotDiagnostics.h"
#include "SnapshotTimeline.h"
#include "SpriteAsset.h"
#include "SpritePickMask.h"
#include "Starfield.h"
#include "StationField.h"
#include "StationState.h"
#include "StoryTeller.h"
#include "ViewLayout.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Neuron
{
class SpriteRenderer;
}

namespace Game
{

/// The backdrop colour: the `BG` layer the art was drawn against, #000000.
inline constexpr std::uint32_t SPACE_COLOR_BGRA = 0xFF000000u;

class FlightScene
{
public:
  FlightScene();
  FlightScene(const FlightScene&) = delete;
  FlightScene& operator=(const FlightScene&) = delete;

  /// Loads the Frigate, the Destroyer, the Miner, the laser, the combat effects, every station, the HUD's art and the selection's
  /// from the baked sprites folder, checks the art has every tag and slice the scene uses and that each station's footprint
  /// matches its placement, builds the pick masks of what a click can pick (the Miner, the rocks and the Starbase), and draws
  /// the HUD's fonts for the renderer's current scale.
  [[nodiscard]] bool Load(Neuron::SpriteRenderer& _renderer, const std::filesystem::path& _spritesFolder, std::string& _outError);

  /// Draws the HUD's fonts again if the renderer's whole-number scale changed with its window. Call after every resize.
  [[nodiscard]] bool ResizeHud(Neuron::SpriteRenderer& _renderer, std::string& _outError);

  /// The debug delay F8 set, each way, and its jitter, for the HUD to show.
  void SetDebugDelay(std::uint64_t _delayMs, std::uint64_t _jitterMs) noexcept;

  /// The player's ore as the server last said (FlightClient::StockpileOre), for the HUD's top bar; nothing before it has.
  void SetStockpileOre(std::optional<std::uint32_t> _ore) noexcept;

  /// The story as the server last said (FlightClient::Story); nothing before it has. Its step is for the objectives and comms
  /// panels; whether the Starbase is lit sets the Starbase dark or lit, at once on the first word and with its PowerUp after
  /// (Design/Story.md §3, ADR-037).
  void SetStory(std::optional<StoryStatus> _status);

  /// The answer to the skip offer that a click on its buttons gave since the last call, for the client to send; nothing if none.
  [[nodiscard]] std::optional<StoryRequest> TakeStoryRequest() noexcept;

  /// One client tick: flies the own ship by _command, the command just sent, with its sequence, and fires a predicted shot
  /// if the gun fires. The delayed clock moves on a tick too.
  void Tick(const ShipCommand& _command);

  /// Takes the server's word: the own ship as of the last command it applied, with _unapplied, the commands sent since,
  /// flown again on top of it; the other ships and the events, for the delayed clock to reach; and which of the own shots
  /// the server fired. While the own ship is lost there is nothing of it to fly or draw.
  void ApplySnapshot(const SectorSnapshot& _snapshot, std::span<const ShipCommand> _unapplied);

  /// Queues this frame's sprites: _tickFraction of the way from the last tick to the next, _deltaMs after the last frame. Keeps
  /// where each sprite was drawn, and in what order, for the clicks of the next frame; draws a bracket round each selected
  /// Miner and the marker of the last order.
  void Render(Neuron::SpriteRenderer& _renderer, float _tickFraction, std::uint64_t _deltaMs);

  /// The server tick the last frame drew the other ships at, for the commands made while it shows (ShipCommand::viewTick); 0
  /// before the first frame drew them.
  [[nodiscard]] std::uint32_t ViewTick() const noexcept
  {
    return m_viewTick;
  }

  /// The view tick of the frame Render will draw at _tickFraction, as the timeline stands now.
  [[nodiscard]] std::uint32_t ViewTickAt(float _tickFraction) const noexcept
  {
    return ViewTickOf(m_timeline.DrawTick(std::clamp(_tickFraction, 0.0f, 1.0f)));
  }

  /// A click of _button at _cursorWindowPixels, with Shift held or not, on what the last frame drew. The HUD has first claim on
  /// it (a Miner's row selects, the skip offer's buttons answer it); otherwise a left-click selects (Selection::Click) and a right-click orders the selected Miners onto the rock or the
  /// Starbase under the cursor, and flashes the order's marker there. Returns the orders, for the client to send.
  [[nodiscard]] std::vector<OrderRequest> Click(Neuron::MouseButton _button, Neuron::PixelPoint _cursorWindowPixels, bool _shift);

  /// Shows _state on the station at _index in STATION_PLACEMENTS from now on (Design/StationStates.md §2): a worse stage plays
  /// a small explosion at its newest breach, destruction the large one, and power coming on to an intact station its PowerUp.
  /// Nothing sets it but F10 yet: the server will, once it holds the stations' states.
  void SetStationState(std::size_t _index, StationState _state);

#if defined(_DEBUG)
  /// F10 steps every station through its states, to see the art, in a Debug build only: On, Dark, powering up, the five
  /// damaged stages, Destroyed, and back to On.
  void StepStationStatesForReview();

  /// F9's shot diagnostics, in a Debug build only (Design/MVP-Combat.md §6). The scene records the own shots into them from each
  /// snapshot and draws them over the world and under the HUD; the executable turns them on and off, hands them the server's
  /// hitboxes and reads their counts for the window title.
  [[nodiscard]] ShotDiagnostics& Diagnostics() noexcept
  {
    return m_shotDiagnostics;
  }
#endif

private:
  struct Station
  {
    StationPlacement placement;
    Neuron::SpriteAsset asset;
    Neuron::PixelPoint topCornerPixels; // the footprint's top corner on the canvas
    StationState state;
    std::optional<std::uint64_t> changedMs;      // when the state last changed, on the render clock; none for its start state
    std::optional<std::uint64_t> powerUpStartMs; // while its PowerUp plays
    std::optional<std::uint64_t> blastStartMs;   // while the explosion of its latest damage plays
    bool blastLarge = false;                     // the large explosion of its destruction, not a stage's small one
    std::size_t blastBreach = 0;                 // where a stage's explosion plays
  };

  /// Another ship the sensors reach, as the delayed clock has it this frame.
  struct OtherShip
  {
    SensedShip ship;
    ShipEngineAnimation animation;
    std::optional<std::uint64_t> muzzleStartMs; // the flash at its gun, while it plays
    std::optional<std::uint64_t> shieldStartMs; // the shield round it, while a hit on it plays
  };

  /// The effects drawn at a ship's size (EffectSizeName).
  struct SizedEffects
  {
    Neuron::SpriteAsset shield;
    Neuron::SpriteAsset explosion;
    Neuron::SpriteAsset arrival;
  };

  /// One of the server's shots that the client predicted: the delayed clock does not draw it again.
  struct OwnShot
  {
    std::uint32_t shotId = 0;
    std::uint32_t tick = 0; // the server's tick it was fired in
  };

  /// The marker of the last order: on the rock it named, or where the Starbase was clicked.
  struct OrderMarker
  {
    PickTarget target;
    Neuron::WorldVector clickedWorld;
    std::uint64_t startMs = 0; // on the render clock
  };

  /// An effect that plays once at a point, drifting with what made it: a hit, an explosion and its debris, an arrival.
  struct PointEffect
  {
    const Neuron::SpriteAsset* asset = nullptr;
    const Neuron::SpriteTag* tag = nullptr;
    Neuron::WorldVector originWorld;
    Neuron::WorldVector velocityTilesPerSecond;
    std::uint64_t startMs = 0; // on the render clock; it was at originWorld then
    std::uint32_t drawId = 0;
    const Neuron::SpriteTag* followTag = nullptr; // in m_debrisAsset: what plays from where this one finished
    std::uint8_t followRampIndex = 0;             // the ramp that follower is drawn in: the ship's faction's
    std::uint8_t rampIndex = 0;                   // the ramp this one is drawn in
  };

  [[nodiscard]] const Neuron::SpriteAsset& AssetFor(ShipClass _shipClass) const noexcept;
  [[nodiscard]] const SizedEffects& EffectsFor(ShipClass _shipClass) const noexcept;

  /// Whether the HUD takes a click at _cursorWindowPixels: a click on a HUD panel is the HUD's, and the world under it is not
  /// picked. The one place the HUD is asked: the Miners panel selects through m_selection, and the skip offer's buttons answer
  /// through m_story.
  [[nodiscard]] bool HudClaimsClick(Neuron::PixelPoint _cursorWindowPixels, Neuron::MouseButton _button, bool _shift);

  /// The class of _shipId, for an event: the own ship's, or the delayed timeline's word, or a Frigate if neither knows.
  [[nodiscard]] ShipClass ClassOf(EntityId _shipId) const noexcept;

  /// The rampIndex to draw _shipId's debris in: its faction's, or as drawn if nothing knows the faction.
  [[nodiscard]] std::uint8_t RampIndexOf(EntityId _shipId) const noexcept;

  /// Hands the events the delayed clock reached at _drawTick to the shots, the hits and the other ships' guns.
  void ReleaseEvents(double _drawTick);

  /// Brings m_others into line with the ships at _drawTick, keeping each one's animation.
  void SyncOtherShips(double _drawTick);

  [[nodiscard]] bool IsOwnShot(std::uint32_t _shotId) const noexcept;
  [[nodiscard]] bool WasOwnShip(EntityId _shipId) const noexcept;

  /// Starts _tag of _asset at _positionWorld, drifting at _velocityTilesPerSecond.
  void StartEffect(const Neuron::SpriteAsset& _asset, std::string_view _tag, Neuron::WorldVector _positionWorld,
                   Neuron::WorldVector _velocityTilesPerSecond = {}, const Neuron::SpriteTag* _followTag = nullptr,
                   std::uint8_t _followRampIndex = 0);

  /// The explosion where a ship of _shipClass was destroyed, and its debris after in the colours of ramp _rampIndex.
  void StartDestruction(const ShipDestroyed& _destroyed, ShipClass _shipClass, std::uint8_t _rampIndex);

  /// The shield round _shipId flashes, if it is drawn.
  void StartShieldHit(EntityId _shipId);

  /// What a ship's hit or ram shows: the shield on it, or the laser's hit at _positionWorld on the hull.
  void StartHit(HitKind _kind, EntityId _shipId, Neuron::WorldVector _positionWorld);

  Neuron::SpriteAsset m_shipAsset;
  Neuron::SpriteAsset m_destroyerAsset;
  Neuron::SpriteAsset m_minerAsset;
  Neuron::SpritePickMask m_minerPickMask;
  Neuron::SpriteAsset m_damageAsset;
  Neuron::SpriteAsset m_debrisAsset;
  Neuron::SpriteAsset m_stationDamageAsset;      // the stations' breaches (StationStates.md §3)
  Neuron::SpriteAsset m_stationDamageSmallAsset; // and on 1 x 1 buildings
  Neuron::SpriteAsset m_stationBlastAsset;       // a stage's explosion
  Neuron::SpriteAsset m_stationWreckBlastAsset;  // a station's destruction
#if defined(_DEBUG)
  std::size_t m_reviewStep = 0; // F10's place in its walk through the states
#endif
  std::array<SizedEffects, SHIP_CLASSES.size()> m_sizedEffects; // by ShipClass
  std::vector<OtherShip> m_others;                              // in the order they were first drawn
  ShipEngineAnimation m_shipAnimation;
  ShipPrediction m_prediction;
  EntityId m_ownShipId = 0;     // 0 before the first snapshot and while the own ship is lost
  bool m_ownShipPresent = true; // false between the own ship's destruction and its return
  std::uint8_t m_ownHullPercent = 100;
  std::uint8_t m_ownShieldPercent = 100;
  ShipClass m_ownShipClass = ShipClass::Frigate;
  Faction m_ownFaction = PLAYER_FACTION;
  std::optional<std::uint64_t> m_shieldStartMs; // the shield round the own ship, while a hit on it plays
  std::vector<EntityId> m_ownShipIds;           // every ship the player has flown: their destruction and arrival play at once
  std::vector<EntityId> m_destroyedIds;         // ships destroyed on the delayed clock that the timeline may still hold
  Neuron::WorldVector m_lostWorld;
  std::vector<Neuron::WorldRect> m_obstaclesWorld; // the stations' footprints, which the own ship and its shots stop at
  std::uint32_t m_clientTick = 0;
  std::uint32_t m_viewTick = 0; // ViewTickOf the last frame's draw tick
  SnapshotTimeline m_timeline;
  Neuron::SpriteAsset m_laserAsset;
  std::array<const Neuron::SpriteTag*, Neuron::DIRECTION_COUNT> m_shotFlyTags{}; // into m_laserAsset, by heading index
  std::optional<std::uint64_t> m_muzzleStartMs;                                  // the flash at the gun, while it plays
  std::vector<PredictedShot> m_predictedShots;                                   // the own ship's, in the present
  std::vector<OwnShot> m_ownShots;                                               // the server's for those, until they end
  std::vector<ShotFired> m_shots;                                                // the rest, on the delayed clock
  std::vector<PointEffect> m_effects;
  std::uint32_t m_nextEffectDrawId = 0;
  std::vector<Station> m_stations;
  RockView m_rocks;                                                       // the belt, drawn on the own ship's tick
  std::array<Neuron::SpriteAsset, ROCK_SPRITE_PATHS.size()> m_rockAssets; // by RockSize
  std::array<Neuron::PixelPoint, ROCK_SPRITE_PATHS.size()> m_rockAnchorsPixels;
  std::array<Neuron::SpritePickMask, ROCK_SPRITE_PATHS.size()> m_rockPickMasks; // by RockSize
  Neuron::SpritePickMask m_starbasePickMask;
  Neuron::SpriteAsset m_rockPuffAsset;
  std::uint32_t m_snapshotTick = 0;        // the newest snapshot's server tick
  std::uint32_t m_lastAppliedSequence = 0; // and the newest command it had applied
  std::uint32_t m_predictedTick = 0;       // the server tick of the newest command flown: the own ship's, and the rocks'
  Camera m_camera;
  Starfield m_starfield;
  std::uint64_t m_renderClockMs = 0;
  Neuron::SpriteAsset m_hudAsset;
  Hud m_hud;
  Neuron::GlyphAtlas m_headingAtlas;
  Neuron::GlyphAtlas m_bodyAtlas;
  std::uint32_t m_headingSlot = 0; // 0 until the fonts are first drawn
  std::uint32_t m_bodySlot = 0;
  int m_hudScale = 0; // the whole-number scale the fonts were drawn for
  std::uint64_t m_delayMs = 0;
  std::uint64_t m_jitterMs = 0;
  // The mouse: what the last frame drew, as picking reads it, and the selection with its art.
  std::vector<DrawnSprite> m_drawn;       // every sprite the last frame ordered, where it drew it
  std::vector<std::size_t> m_drawOrder;   // indices into m_drawn, back to front
  Neuron::ViewLayout m_drawnLayout;       // the view the last frame was drawn at
  Neuron::PixelPoint m_drawnCameraPixels; // and the camera's top-left corner then
  Selection m_selection;
  Neuron::SpriteAsset m_selectionAsset;
  SelectionArt m_selectionArt;
  std::optional<OrderMarker> m_orderMarker;
  std::optional<std::uint32_t> m_stockpileOre;
  std::vector<MinerRow> m_minerRows; // the Miners panel's, from the newest snapshot
  StoryTeller m_story;               // what the objectives and comms panels show
  std::optional<bool> m_starbaseLit; // as the server last said; nothing before its first word
  std::optional<StoryRequest> m_storyRequest;
#if defined(_DEBUG)
  ShotDiagnostics m_shotDiagnostics; // F9's, in a Debug build only
#endif
};

} // namespace Game
