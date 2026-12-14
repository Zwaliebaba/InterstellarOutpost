#include "pch.h"

#include "FlightScene.h"

#include "DrawOrder.h"
#include "FactionColors.h"
#include "FlightTuning.h"
#include "GlyphRasterizer.h"
#include "HullBox.h"
#include "LaserArt.h"
#include "SafeZones.h"
#include "ShipEffects.h"
#include "ShipFlight.h"
#include "SpriteAnimator.h"
#include "SpriteRenderer.h"

#include <iterator>
#include <tuple>

namespace Game
{

namespace
{

constexpr std::string_view SHIP_SPRITE = "Spaceships/Spaceship-Frigate";
constexpr std::string_view DESTROYER_SPRITE = "Spaceships/Spaceship-Destroyer"; // the drones' stand-in (MVP-Combat.md §0)
constexpr std::string_view MINER_SPRITE = "Spaceships/Spaceship-Miner";         // the players' Miners (MVP-Mining.md §4)
constexpr std::string_view LASER_SPRITE = "Effects/Effect-Laser";
constexpr std::string_view MUZZLE_TAG = "Muzzle";
constexpr std::string_view HIT_TAG = "Hit";

// The combat effects (MVP-Combat.md §1, ADR-014). None has slices; each is drawn round the middle of its canvas, as the
// laser is. The shield, the explosion and the arrival come in sizes, by the ship's class (ADR-015).
constexpr std::string_view DAMAGE_SPRITE = "Effects/Effect-Damage";
constexpr std::string_view LIGHT_DAMAGE_TAG = "Light_Loop";
constexpr std::string_view HEAVY_DAMAGE_TAG = "Heavy_Loop";
constexpr std::string_view SHIELD_SPRITE = "Effects/Effect-Shield-";
constexpr std::string_view EXPLOSION_SPRITE = "Effects/Effect-Explosion-";
constexpr std::string_view EXPLODE_TAG = "Explode";
constexpr std::string_view DEBRIS_SPRITE = "Effects/Effect-Debris";
constexpr std::string_view ARRIVAL_SPRITE = "Effects/Effect-FTL-";
constexpr std::string_view JUMP_IN_TAG = "JumpIn";

// The stations' states (Design/StationStates.md): the breaches' fire and smoke, anchored on their Breach slice, and the
// explosions of a stage and of destruction.
constexpr std::string_view STATION_DAMAGE_SPRITE = "Effects/Effect-StationDamage";
constexpr std::string_view STATION_DAMAGE_SMALL_SPRITE = "Effects/Effect-StationDamage-Small";
constexpr std::string_view STATION_DAMAGE_ANCHOR = "Breach";
constexpr std::string_view STATION_BLAST_SPRITE = "Effects/Effect-Explosion-Small";
constexpr std::string_view STATION_WRECK_BLAST_SPRITE = "Effects/Effect-Explosion-Large";
// Breaches start their loops this far apart, so five fires on one station do not flicker in step.
constexpr std::uint64_t BREACH_PHASE_MS = 230;

// Draw ids stay the same from frame to frame, so equal keys never swap: the ship, then the stations in placement order,
// then other ships by entity id, shots by the server's id or the command that fired them, and effects by the order they
// started in.
constexpr std::uint32_t SHIP_DRAW_ID = 0;
constexpr std::uint32_t ROCK_DRAW_IDS = 0x10000000u; // by rock id, after the stations
constexpr std::uint32_t ROCK_DRAW_ID_MASK = 0x0FFFFFFFu;
constexpr std::uint32_t OTHER_SHIP_DRAW_IDS = 0x20000000u;
constexpr std::uint32_t OTHER_SHIP_DRAW_ID_MASK = 0x1FFFFFFFu;
constexpr std::uint32_t SHOT_DRAW_IDS = 0x40000000u;
constexpr std::uint32_t PREDICTED_SHOT_DRAW_IDS = SHOT_DRAW_IDS | 0x20000000u; // by command sequence
constexpr std::uint32_t SHOT_DRAW_ID_MASK = 0x1FFFFFFFu;
constexpr std::uint32_t EFFECT_DRAW_IDS = 0x80000000u;
constexpr std::uint32_t DRAW_ID_MASK = 0x3FFFFFFFu;

// A shot or a hit is a point in the world; for the draw order it is a square this big round it.
constexpr float EFFECT_HALF_EXTENT_TILES = 0.05f;

std::filesystem::path SidecarPath(const std::filesystem::path& _spritesFolder, std::string_view _spritePath)
{
  return _spritesFolder / std::filesystem::path(std::string(_spritePath) + ".json");
}

Neuron::PixelRect CanvasBounds(const Neuron::SpriteSheet& _sheet, Neuron::PixelPoint _canvasOriginPixels) noexcept
{
  return {_canvasOriginPixels.x, _canvasOriginPixels.y, _sheet.CanvasWidthPixels(), _sheet.CanvasHeightPixels()};
}

/// The laser's art is drawn round the middle of its canvas: that is the point that sits on the shot, the gun or the hit.
Neuron::PixelPoint CanvasCenter(const Neuron::SpriteSheet& _sheet) noexcept
{
  return {_sheet.CanvasWidthPixels() / 2, _sheet.CanvasHeightPixels() / 2};
}

Neuron::WorldRect EffectBoundsWorld(Neuron::WorldVector _positionWorld) noexcept
{
  return {_positionWorld.x - EFFECT_HALF_EXTENT_TILES, _positionWorld.y - EFFECT_HALF_EXTENT_TILES,
          _positionWorld.x + EFFECT_HALF_EXTENT_TILES, _positionWorld.y + EFFECT_HALF_EXTENT_TILES};
}

Neuron::PixelPoint SlicePoint(const Neuron::SpriteSheet& _sheet, const std::string& _name) noexcept
{
  const Neuron::SpriteSlice* slice = _sheet.FindSlice(_name);
  return slice != nullptr ? Neuron::PixelPoint{slice->boundsPixels.x, slice->boundsPixels.y} : Neuron::PixelPoint{};
}

/// Something to draw this frame, with the sprites drawn straight over it: on a ship, its damage, its shield, the flash at
/// its gun and, on a Miner cutting a rock, the sparks at its cutter head.
struct Drawable
{
  std::optional<Neuron::SpriteInstance> sprite;                  // nothing for an empty frame
  std::array<std::optional<Neuron::SpriteInstance>, 6> overlays; // a station's are its five breaches and an explosion
};

} // namespace

// Until the first snapshot arrives, the ship stands where every ship enters the field.
FlightScene::FlightScene()
  : m_prediction(ShipFlight(SHIP_START_WORLD, SHIP_START_FACING).State(), 0, MvpSafeZones()),
    m_lostWorld(SHIP_START_WORLD)
{
  m_obstaclesWorld.reserve(STATION_PLACEMENTS.size());
  for (const StationPlacement& placement : STATION_PLACEMENTS)
  {
    m_obstaclesWorld.push_back(FootprintWorld(placement));
  }
}

bool FlightScene::Load(Neuron::SpriteRenderer& _renderer, const std::filesystem::path& _spritesFolder, std::string& _outError)
{
  _renderer.SetColorRamps(HULL_RAMP, ReplacementRamps());
  ShipEngineAnimation destroyerCheck;
  ShipEngineAnimation minerCheck;
  if (!Neuron::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, SHIP_SPRITE), m_shipAsset, _outError) ||
      !ShipEngineAnimation::Create(m_shipAsset.Sheet(), SHIP_START_FACING, m_shipAnimation, _outError) ||
      !Neuron::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, DESTROYER_SPRITE), m_destroyerAsset, _outError) ||
      !ShipEngineAnimation::Create(m_destroyerAsset.Sheet(), SHIP_START_FACING, destroyerCheck, _outError) ||
      !Neuron::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, MINER_SPRITE), m_minerAsset, _outError, &m_minerPickMask) ||
      !ShipEngineAnimation::Create(m_minerAsset.Sheet(), SHIP_START_FACING, minerCheck, _outError))
  {
    return false;
  }
  if (!Neuron::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, LASER_SPRITE), m_laserAsset, _outError))
  {
    return false;
  }
  for (const std::string_view tag : {MUZZLE_TAG, HIT_TAG})
  {
    if (m_laserAsset.Sheet().FindTag(tag) == nullptr)
    {
      _outError = std::string(LASER_SPRITE) + " has no tag " + std::string(tag);
      return false;
    }
  }
  for (int index = 0; index < Neuron::DIRECTION_COUNT; ++index)
  {
    const Neuron::Direction direction = Neuron::DirectionFromIndex(index);
    for (const auto& [asset, spritePath] :
         {std::pair{&m_shipAsset, SHIP_SPRITE}, std::pair{&m_destroyerAsset, DESTROYER_SPRITE}, std::pair{&m_minerAsset, MINER_SPRITE}})
    {
      for (const std::string_view slice : {"Pivot", "Gun"})
      {
        const std::string name = Neuron::DirectionName(slice, direction);
        if (asset->Sheet().FindSlice(name) == nullptr)
        {
          _outError = std::string(spritePath) + " has no slice " + name;
          return false;
        }
      }
    }
    // The laser keeps 8-direction art: each of the 16 headings borrows the nearest of its Fly tags.
    const std::string fly = "Fly_D" + std::to_string(LaserFlyNumber(direction));
    m_shotFlyTags[static_cast<std::size_t>(index)] = m_laserAsset.Sheet().FindTag(fly);
    if (m_shotFlyTags[static_cast<std::size_t>(index)] == nullptr)
    {
      _outError = std::string(LASER_SPRITE) + " has no tag " + fly;
      return false;
    }
  }

  std::vector<std::tuple<Neuron::SpriteAsset*, std::string, std::vector<std::string_view>>> effects = {
    {&m_damageAsset, std::string(DAMAGE_SPRITE), {LIGHT_DAMAGE_TAG, HEAVY_DAMAGE_TAG}},
    {&m_debrisAsset, std::string(DEBRIS_SPRITE), {DEBRIS_TAGS.begin(), DEBRIS_TAGS.end()}},
    {&m_stationDamageAsset, std::string(STATION_DAMAGE_SPRITE), {LIGHT_DAMAGE_TAG, HEAVY_DAMAGE_TAG}},
    {&m_stationDamageSmallAsset, std::string(STATION_DAMAGE_SMALL_SPRITE), {LIGHT_DAMAGE_TAG, HEAVY_DAMAGE_TAG}},
    {&m_stationBlastAsset, std::string(STATION_BLAST_SPRITE), {EXPLODE_TAG}},
    {&m_stationWreckBlastAsset, std::string(STATION_WRECK_BLAST_SPRITE), {EXPLODE_TAG}}};
  for (const ShipClass shipClass : SHIP_CLASSES)
  {
    SizedEffects& sized = m_sizedEffects[static_cast<std::size_t>(shipClass)];
    const std::string size(EffectSizeName(shipClass));
    effects.emplace_back(&sized.shield, std::string(SHIELD_SPRITE) + size, std::vector{HIT_TAG});
    effects.emplace_back(&sized.explosion, std::string(EXPLOSION_SPRITE) + size, std::vector{EXPLODE_TAG});
    effects.emplace_back(&sized.arrival, std::string(ARRIVAL_SPRITE) + size, std::vector{JUMP_IN_TAG});
  }
  for (const auto& [asset, spritePath, tags] : effects)
  {
    if (!Neuron::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, spritePath), *asset, _outError))
    {
      return false;
    }
    for (const std::string_view tag : tags)
    {
      if (asset->Sheet().FindTag(tag) == nullptr)
      {
        _outError = std::string(spritePath) + " has no tag " + std::string(tag);
        return false;
      }
    }
  }

  for (const auto& [asset, spritePath] :
       {std::pair{&m_stationDamageAsset, STATION_DAMAGE_SPRITE}, std::pair{&m_stationDamageSmallAsset, STATION_DAMAGE_SMALL_SPRITE}})
  {
    if (asset->Sheet().FindSlice(STATION_DAMAGE_ANCHOR) == nullptr)
    {
      _outError = std::string(spritePath) + " has no slice " + std::string(STATION_DAMAGE_ANCHOR);
      return false;
    }
  }

  m_stations.reserve(STATION_PLACEMENTS.size());
  for (const StationPlacement& placement : STATION_PLACEMENTS)
  {
    Station station;
    station.placement = placement;
    station.state = placement.startState; // as it has been since long before the session: a wreck is cold, not smouldering
    // The Starbase is where Miners dock: a right-click on it orders them home, so a click needs its shape.
    Neuron::SpritePickMask* pickMask = placement.spritePath == STARBASE_SPRITE_PATH ? &m_starbasePickMask : nullptr;
    if (!Neuron::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, placement.spritePath), station.asset, _outError, pickMask))
    {
      return false;
    }
    const std::optional<FootprintSlice> footprint = ReadFootprint(station.asset.Sheet());
    if (!footprint.has_value() || footprint->sizeXTiles != placement.sizeXTiles || footprint->sizeYTiles != placement.sizeYTiles)
    {
      _outError = std::string(placement.spritePath) + ": its Footprint slice is missing or does not match the placement's " +
                  std::to_string(placement.sizeXTiles) + "x" + std::to_string(placement.sizeYTiles);
      return false;
    }
    station.topCornerPixels = footprint->topCornerPixels;
    m_stations.push_back(std::move(station));
  }

  // The rocks, one sprite a size, and the puff where one shrinks or goes (ADR-023).
  for (std::size_t index = 0; index < ROCK_SPRITE_PATHS.size(); ++index)
  {
    if (!Neuron::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, ROCK_SPRITE_PATHS[index]), m_rockAssets[index], _outError,
                                   &m_rockPickMasks[index]))
    {
      return false;
    }
    m_rockAnchorsPixels[index] = RockAnchorPixels(m_rockAssets[index].Sheet());
  }
  if (!Neuron::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, ROCK_PUFF_SPRITE_PATH), m_rockPuffAsset, _outError))
  {
    return false;
  }
  if (m_rockPuffAsset.Sheet().FindTag(ROCK_PUFF_TAG) == nullptr)
  {
    _outError = std::string(ROCK_PUFF_SPRITE_PATH) + " has no tag " + std::string(ROCK_PUFF_TAG);
    return false;
  }

  HudArt hudArt;
  if (!Neuron::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, HUD_SPRITE), m_hudAsset, _outError) ||
      !ReadHudArt(m_hudAsset.Sheet(), m_hudAsset.TextureSlot(), hudArt, _outError))
  {
    return false;
  }
  m_hud.SetArt(hudArt);

  // The selection bracket and the order marker, drawn in the world (ADR-029).
  if (!Neuron::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, SELECTION_SPRITE), m_selectionAsset, _outError) ||
      !ReadSelectionArt(m_selectionAsset.Sheet(), m_selectionArt, _outError))
  {
    return false;
  }
  return ResizeHud(_renderer, _outError);
}

bool FlightScene::ResizeHud(Neuron::SpriteRenderer& _renderer, std::string& _outError)
{
  // Text is drawn at the window's own resolution, its size a whole number of art pixels (ADR-021): a new scale needs new glyphs.
  const int scale = _renderer.Layout().standardScale;
  if (scale == m_hudScale)
  {
    return true;
  }
  Neuron::GlyphRasterizer rasterizer;
  if (!rasterizer.Create(_outError))
  {
    return false;
  }
  for (const auto& [request, atlas, slot] : {std::tuple{HeadingFontRequest(scale), &m_headingAtlas, &m_headingSlot},
                                             std::tuple{BodyFontRequest(scale), &m_bodyAtlas, &m_bodySlot}})
  {
    std::wstring familyUsed;
    if (!rasterizer.Rasterize(request, *atlas, familyUsed, _outError))
    {
      _outError.insert(0, "The HUD's font could not be drawn: ");
      return false;
    }
    if (familyUsed != request.familyName)
    {
      OutputDebugStringW((L"HUD: " + request.familyName + L" is not installed; drawing with " + familyUsed + L".\n").c_str());
    }
    const auto width = static_cast<std::uint32_t>(atlas->WidthPixels());
    const auto height = static_cast<std::uint32_t>(atlas->HeightPixels());
    const bool uploaded = *slot == 0 ? _renderer.LoadTexture(width, height, atlas->Pixels(), *slot, _outError)
                                     : _renderer.ReplaceTexture(*slot, width, height, atlas->Pixels(), _outError);
    if (!uploaded)
    {
      return false;
    }
  }
  m_hud.SetFonts({&m_headingAtlas, m_headingSlot}, {&m_bodyAtlas, m_bodySlot});
  m_hudScale = scale;
  return true;
}

void FlightScene::SetDebugDelay(std::uint64_t _delayMs, std::uint64_t _jitterMs) noexcept
{
  m_delayMs = _delayMs;
  m_jitterMs = _jitterMs;
}

void FlightScene::SetStockpileOre(std::optional<std::uint32_t> _ore) noexcept
{
  m_stockpileOre = _ore;
}

void FlightScene::SetStory(std::optional<StoryStatus> _status)
{
  if (!_status.has_value())
  {
    return;
  }
  m_story.Hear(_status->step, m_clientTick);
  if (m_starbaseLit == _status->starbaseLit)
  {
    return;
  }
  const auto starbase =
    std::ranges::find(m_stations, STARBASE_SPRITE_PATH, [](const Station& _station) { return _station.placement.spritePath; });
  if (starbase != m_stations.end())
  {
    const StationState state{StationStage::Intact, _status->starbaseLit};
    if (m_starbaseLit.has_value())
    {
      SetStationState(static_cast<std::size_t>(starbase - m_stations.begin()), state); // lights up with its PowerUp
    }
    else
    {
      starbase->state = state; // as it was before the session: no PowerUp for a Starbase lit long ago
    }
  }
  m_starbaseLit = _status->starbaseLit;
}

std::optional<StoryRequest> FlightScene::TakeStoryRequest() noexcept
{
  return std::exchange(m_storyRequest, std::nullopt);
}

void FlightScene::Tick(const ShipCommand& _command)
{
  ++m_clientTick;
  m_timeline.AdvanceTick();
  // The rocks are where they will be when the server applies this command, as the ship is.
  m_predictedTick = PredictedServerTick(m_snapshotTick, m_lastAppliedSequence, _command.sequence);
  const RockScene rocks{m_rocks.Rocks(), m_predictedTick};
  if (!m_ownShipPresent || !m_prediction.Step(_command, m_obstaclesWorld, rocks))
  {
    return;
  }
  const ShipFlightState& ship = m_prediction.State();
  m_predictedShots.push_back(PredictShot(m_clientTick, _command.sequence, ship.positionWorld, ship.facing, m_obstaclesWorld, rocks));
  m_muzzleStartMs = m_renderClockMs;
}

void FlightScene::ApplySnapshot(const SectorSnapshot& _snapshot, std::span<const ShipCommand> _unapplied)
{
  m_timeline.Add(_snapshot);

  // The belt, on the own ship's tick: a rock that shrank or went puffs where it is drawn now.
  if (_snapshot.tick > m_snapshotTick)
  {
    m_snapshotTick = _snapshot.tick;
    m_lastAppliedSequence = _snapshot.lastAppliedSequence;
    m_predictedTick =
      _unapplied.empty() ? m_snapshotTick : PredictedServerTick(m_snapshotTick, m_lastAppliedSequence, _unapplied.back().sequence);
  }
  m_rocks.Apply(_snapshot, static_cast<double>(m_predictedTick));
  for (const Neuron::WorldVector puffWorld : m_rocks.TakePuffs())
  {
    StartEffect(m_rockPuffAsset, ROCK_PUFF_TAG, puffWorld);
  }
  // The Steward speaks of a Miner lost, and of the first drone the sensors reach (Design/Story.md §4).
  std::vector<MinerRow> minerRows = MinerRows(_snapshot.minerSlots, _snapshot.ships);
  for (std::size_t index = 0; index < std::min(minerRows.size(), m_minerRows.size()); ++index)
  {
    if (minerRows[index].activity == MinerActivity::Destroyed && m_minerRows[index].activity != MinerActivity::Destroyed)
    {
      m_story.NoteMinerLost(m_clientTick);
    }
  }
  m_minerRows = std::move(minerRows);
  if (std::ranges::any_of(_snapshot.ships, [](const SensedShip& _sensed) { return _sensed.faction == ENEMY_FACTION; }))
  {
    m_story.NoteDroneSensed(m_clientTick);
  }

  // The own ship's shots, which the client fired already: the server's is matched to the prediction by the command that
  // fired it. The ship may have been lost since, so the one it was counts too.
  const auto isOwnShip = [this, &_snapshot](EntityId _id) { return _id != 0 && (_id == _snapshot.ownShipId || _id == m_ownShipId); };
  for (const ShotFired& fired : _snapshot.shotsFired)
  {
    const auto predicted =
      std::ranges::find_if(m_predictedShots, [&fired](const PredictedShot& _predicted)
                           { return _predicted.shot.shotId == 0 && _predicted.shot.shooterSequence == fired.shooterSequence; });
    if (!isOwnShip(fired.shooterId) || predicted == m_predictedShots.end())
    {
      continue; // a shot the client did not predict, such as a repeat of a late command, is drawn as the server says
    }
    predicted->shot.shotId = fired.shotId;
    m_ownShots.push_back({fired.shotId, fired.tick});
  }
  for (const ShotEnded& ended : _snapshot.shotsEnded)
  {
    // A ship the server says it struck: the shot stops now, and the hit plays when the delayed clock reaches it.
    if ((ended.reason == ShotEndReason::Shield || ended.reason == ShotEndReason::Hull) && IsOwnShot(ended.shotId))
    {
      std::erase_if(m_predictedShots, [&ended](const PredictedShot& _predicted) { return _predicted.shot.shotId == ended.shotId; });
    }
  }
  // A shot the server has had the command for and did not fire never left the gun; one that has flown its way is done.
  std::erase_if(m_predictedShots,
                [&_snapshot](const PredictedShot& _predicted)
                {
                  return (_predicted.shot.shotId == 0 && _predicted.shot.shooterSequence <= _snapshot.lastAppliedSequence) ||
                         (_predicted.shot.shotId != 0 && _predicted.finished);
                });

  // The own ship's destruction and return play now, in the present with the ship, not on the delayed clock.
  for (const ShipDestroyed& destroyed : _snapshot.destroyed)
  {
    if (destroyed.shipId == m_ownShipId && m_ownShipId != 0)
    {
      StartDestruction(destroyed, m_ownShipClass, RampIndexFor(m_ownFaction));
      m_shieldStartMs.reset();
    }
  }
  if (_snapshot.ownShipId != 0 && !WasOwnShip(_snapshot.ownShipId))
  {
    m_ownShipIds.push_back(_snapshot.ownShipId);
  }
  // A selected Miner that is no longer among the player's is let go: destroyed, it comes back as a new ship (ADR-029).
  std::vector<EntityId> ownMinerIds;
  for (const SensedShip& sensed : _snapshot.ships)
  {
    if (sensed.ownedByYou && sensed.shipClass == ShipClass::Miner)
    {
      ownMinerIds.push_back(sensed.id);
    }
  }
  m_selection.DropMissing(ownMinerIds);
  const auto ownSensed = std::ranges::find(_snapshot.ships, _snapshot.ownShipId, &SensedShip::id);
  if (ownSensed != _snapshot.ships.end())
  {
    if (ownSensed->id == m_ownShipId && m_ownShieldPercent > 0 && ownSensed->shieldPercent == 0)
    {
      m_story.NoteShieldsDown(m_clientTick);
    }
    m_ownHullPercent = ownSensed->hullPercent;
    m_ownShieldPercent = ownSensed->shieldPercent;
    m_ownShipClass = ownSensed->shipClass;
    m_ownFaction = ownSensed->faction;
  }
  for (const ShipArrived& arrived : _snapshot.arrived)
  {
    if (arrived.shipId == _snapshot.ownShipId && _snapshot.ownShipId != 0)
    {
      StartEffect(EffectsFor(m_ownShipClass).arrival, JUMP_IN_TAG, arrived.positionWorld);
    }
  }

  // The own ship: lost, back as a new ship, or the same one corrected.
  if (_snapshot.ownShipId == 0)
  {
    m_ownShipPresent = false;
    m_lostWorld = _snapshot.ownShip.positionWorld;
  }
  else if (_snapshot.ownShipId != m_ownShipId)
  {
    // A new ship starts where the server put it, with nothing to blend from. One after another is the Frigate back from its loss.
    if (m_ownShipId != 0 || !m_ownShipPresent)
    {
      m_story.NoteFrigateBack(m_clientTick);
    }
    m_ownShipPresent = true;
    m_prediction = ShipPrediction(_snapshot.ownShip, _snapshot.ownLaserCooldownTicks, MvpSafeZones());
    for (const ShipCommand& command : _unapplied)
    {
      static_cast<void>(
        m_prediction.Step(command, m_obstaclesWorld,
                          {m_rocks.Rocks(), PredictedServerTick(_snapshot.tick, _snapshot.lastAppliedSequence, command.sequence)}));
    }
  }
  else
  {
    m_prediction.Reconcile(_snapshot.ownShip, _snapshot.ownLaserCooldownTicks, _unapplied, m_obstaclesWorld, m_rocks.Rocks(),
                           _snapshot.tick);
  }
  m_ownShipId = _snapshot.ownShipId;
#if defined(_DEBUG)
  // Every ship the player has flown, this one included: a shot from one since lost still ends somewhere.
  m_shotDiagnostics.Record(_snapshot, m_ownShipIds, m_renderClockMs);
#endif
}

void FlightScene::Render(Neuron::SpriteRenderer& _renderer, float _tickFraction, std::uint64_t _deltaMs)
{
  m_renderClockMs += _deltaMs;
  const float deltaSeconds = static_cast<float>(_deltaMs) / 1000.0f;
  const float fraction = std::clamp(_tickFraction, 0.0f, 1.0f);
  m_prediction.Blend(_deltaMs);

  // Everything but the own ship and its shots, on the delayed clock.
  const double drawTick = m_timeline.DrawTick(fraction);
  m_viewTick = ViewTickOf(drawTick);
  ReleaseEvents(drawTick);
  SyncOtherShips(drawTick);

  // The one rounding of the ship's position (MVP-Flight.md §3), from the predicted position between the last two ticks
  // and what is left of the server's correction. While it is lost the view stays where it went.
  const ShipFlightState& ship = m_prediction.State();
  const Neuron::WorldVector shipWorld = m_ownShipPresent ? m_prediction.DrawnPositionWorld(fraction) : m_lostWorld;
  const Neuron::PixelPoint shipAnchorPixels = Neuron::RoundToPixel(Neuron::Project(shipWorld));

  m_shipAnimation.Update(ship.facing, m_ownShipPresent && ship.speedTilesPerSecond > 0.0f, _deltaMs);
  m_camera.Update(m_ownShipPresent ? ship.velocityTilesPerSecond : Neuron::WorldVector{}, deltaSeconds);
  const Neuron::PixelSize viewPixels = _renderer.Layout().viewPixels;
  const Neuron::PixelPoint cameraPixels = m_camera.TopLeftPixels(shipAnchorPixels, viewPixels);

  // The backdrop goes down first, under everything.
  for (const VisibleStar& star : m_starfield.Visible(cameraPixels, viewPixels))
  {
    Neuron::SpriteInstance instance;
    instance.xPixels = star.screenPixels.x;
    instance.yPixels = star.screenPixels.y;
    instance.widthPixels = 1;
    instance.heightPixels = 1;
    instance.textureSlot = Neuron::SOLID_COLOR_SLOT;
    instance.colorBgra = star.colorBgra;
    _renderer.Draw(instance);
  }

  const Neuron::SpriteSheet& laserSheet = m_laserAsset.Sheet();
  const Neuron::PixelPoint laserCenterPixels = CanvasCenter(laserSheet);

  // Every object with its world footprint, its screen bounds and what draws it, and what a click finds there: one list, from
  // one placement, which the drawing below and the next frame's clicks both read (ADR-029).
  std::vector<Neuron::DrawOrderItem> items;
  std::vector<Drawable> drawables;
  items.reserve(m_stations.size() + m_rocks.Rocks().size() + m_others.size() + m_shots.size() + m_predictedShots.size() + m_effects.size() +
                1);
  drawables.reserve(items.capacity());
  m_drawn.clear();
  m_drawn.reserve(items.capacity());
  const auto add = [this, &items, &drawables](const Neuron::SpriteAsset& _asset, std::uint32_t _frameIndex,
                                              Neuron::PixelPoint _originPixels, const Neuron::WorldRect& _footprintWorld,
                                              std::uint32_t _drawId, PickTarget _target = {},
                                              const Neuron::SpritePickMask* _pickMask = nullptr) -> Drawable&
  {
    Neuron::SpriteInstance instance;
    Drawable& drawable = drawables.emplace_back();
    if (_asset.FrameInstance(_frameIndex, _originPixels, instance))
    {
      drawable.sprite = instance;
    }
    items.push_back({_footprintWorld, CanvasBounds(_asset.Sheet(), _originPixels), _drawId});
    m_drawn.push_back({_target, _pickMask, _frameIndex, _originPixels});
    return drawable;
  };

  // A once-through animation of _asset's _tag over a ship, centred on _atPixels, until it finishes.
  const auto overlayOnce = [this](const Neuron::SpriteAsset& _asset, std::string_view _tag, Neuron::PixelPoint _atPixels,
                                  std::optional<std::uint64_t>& _startMs, std::optional<Neuron::SpriteInstance>& _outOverlay)
  {
    if (!_startMs.has_value())
    {
      return;
    }
    const Neuron::SpriteSheet& sheet = _asset.Sheet();
    const Neuron::AnimationPosition position =
      Neuron::FrameAt(sheet, *sheet.FindTag(_tag), m_renderClockMs - *_startMs, Neuron::PlayMode::Hold);
    Neuron::SpriteInstance instance;
    if (position.finished)
    {
      _startMs.reset();
    }
    else if (_asset.FrameInstance(position.frameIndex, _atPixels - CanvasCenter(sheet), instance))
    {
      _outOverlay = instance;
    }
  };

  // A ship, anchored on its Pivot, with its damage stage on the Pivot, the shield round it while a hit on it plays, the
  // flash at its gun, and a Miner's sparks at its cutter head, its Gun point, for as long as it is cutting.
  const auto addShip = [this, &add, &overlayOnce, cameraPixels](
                         ShipClass _shipClass, std::uint8_t _rampIndex, const ShipEngineAnimation& _animation, Neuron::Direction _facing,
                         Neuron::WorldVector _positionWorld, std::uint8_t _hullPercent, std::optional<std::uint64_t>& _shieldStartMs,
                         std::optional<std::uint64_t>& _muzzleStartMs, bool _mining, std::uint32_t _drawId, PickTarget _target)
  {
    const Neuron::SpriteAsset& asset = AssetFor(_shipClass);
    const Neuron::SpriteSheet& sheet = asset.Sheet();
    const Neuron::PixelPoint pivotPixels = Neuron::RoundToPixel(Neuron::Project(_positionWorld)) - cameraPixels;
    const Neuron::PixelPoint originPixels = pivotPixels - SlicePoint(sheet, Neuron::DirectionName("Pivot", _facing));
    // Only an own Miner is picked; every other ship is drawn for a click to pass through (MVP-Mining.md §5).
    const Neuron::SpritePickMask* pickMask = _target.kind == PickKind::OwnMiner ? &m_minerPickMask : nullptr;
    Drawable& drawn = add(asset, _animation.FrameIndex(), originPixels, ShipBoundsWorld(_positionWorld, ShipHalfExtentTiles(_shipClass)),
                          _drawId, _target, pickMask);
    if (drawn.sprite.has_value())
    {
      drawn.sprite->rampIndex = _rampIndex;
    }

    const DamageStage stage = DamageStageFor(_hullPercent);
    if (stage != DamageStage::None)
    {
      const Neuron::SpriteSheet& damageSheet = m_damageAsset.Sheet();
      const Neuron::SpriteTag& tag = *damageSheet.FindTag(stage == DamageStage::Heavy ? HEAVY_DAMAGE_TAG : LIGHT_DAMAGE_TAG);
      const Neuron::AnimationPosition position = Neuron::FrameAt(damageSheet, tag, m_renderClockMs, Neuron::PlayMode::Loop);
      Neuron::SpriteInstance instance;
      if (m_damageAsset.FrameInstance(position.frameIndex, pivotPixels - CanvasCenter(damageSheet), instance))
      {
        // Smoke and scorch are not hull: some of the smoke's greys sit on hull steps, so the overlay is drawn without a swap.
        drawn.overlays[0] = instance;
      }
    }
    overlayOnce(EffectsFor(_shipClass).shield, HIT_TAG, pivotPixels, _shieldStartMs, drawn.overlays[1]);
    const Neuron::PixelPoint gunPixels = originPixels + SlicePoint(sheet, Neuron::DirectionName("Gun", _facing));
    overlayOnce(m_laserAsset, MUZZLE_TAG, gunPixels, _muzzleStartMs, drawn.overlays[2]);
    if (_mining)
    {
      const Neuron::SpriteSheet& sparkSheet = m_rockPuffAsset.Sheet();
      const Neuron::AnimationPosition position =
        Neuron::FrameAt(sparkSheet, *sparkSheet.FindTag(ROCK_PUFF_TAG), m_renderClockMs, Neuron::PlayMode::Loop);
      Neuron::SpriteInstance instance;
      if (m_rockPuffAsset.FrameInstance(position.frameIndex, gunPixels - CanvasCenter(sparkSheet), instance))
      {
        drawn.overlays[3] = instance;
      }
    }
  };

  if (m_ownShipPresent)
  {
    addShip(m_ownShipClass, RampIndexFor(m_ownFaction), m_shipAnimation, ship.facing, shipWorld, m_ownHullPercent, m_shieldStartMs,
            m_muzzleStartMs, false, SHIP_DRAW_ID, {});
  }

  for (OtherShip& other : m_others)
  {
    other.animation.Update(other.ship.facing, other.ship.thrusting, _deltaMs);
    const bool ownMiner = other.ship.ownedByYou && other.ship.shipClass == ShipClass::Miner;
    addShip(other.ship.shipClass, RampIndexFor(other.ship.faction), other.animation, other.ship.facing, other.ship.positionWorld,
            other.ship.hullPercent, other.shieldStartMs, other.muzzleStartMs, other.ship.mining,
            OTHER_SHIP_DRAW_IDS | (other.ship.id & OTHER_SHIP_DRAW_ID_MASK),
            ownMiner ? PickTarget{PickKind::OwnMiner, other.ship.id} : PickTarget{});
  }

  std::uint32_t drawId = SHIP_DRAW_ID + 1;
  // Each station in its state (StationStates.md §3): the state's tag, or a building without states its one animation; the
  // fire and smoke at its breaches; and the explosion of its latest damage while it plays.
  for (Station& station : m_stations)
  {
    const Neuron::SpriteSheet& sheet = station.asset.Sheet();
    const Neuron::PixelPoint anchorPixels = Neuron::ProjectTile(station.placement.columnTiles, station.placement.rowTiles);
    const Neuron::PixelPoint originPixels = anchorPixels - cameraPixels - station.topCornerPixels;
    std::optional<Neuron::AnimationPosition> position;
    if (station.powerUpStartMs.has_value())
    {
      const Neuron::AnimationPosition up =
        Neuron::FrameAt(sheet, *sheet.FindTag(POWER_UP_TAG), m_renderClockMs - *station.powerUpStartMs, Neuron::PlayMode::Hold);
      if (up.finished)
      {
        station.powerUpStartMs.reset();
      }
      else
      {
        position = up;
      }
    }
    if (!position.has_value())
    {
      const Neuron::SpriteTag* tag = sheet.FindTag(StationStateTag(station.state));
      position = Neuron::FrameAt(sheet, tag != nullptr ? *tag : sheet.WholeSheet(), m_renderClockMs, Neuron::PlayMode::Loop);
    }
    const bool starbase = station.placement.spritePath == STARBASE_SPRITE_PATH;
    Drawable& drawn = add(station.asset, position->frameIndex, originPixels, FootprintWorld(station.placement), drawId++,
                          starbase ? PickTarget{PickKind::Starbase, 0} : PickTarget{}, starbase ? &m_starbasePickMask : nullptr);

    const bool smouldering = station.changedMs.has_value() && m_renderClockMs - *station.changedMs < WRECK_SMOULDER_MS;
    const std::array<BreachOverlay, STATION_BREACH_COUNT> overlays = BreachOverlays(station.state.stage, smouldering);
    const Neuron::SpriteAsset& damage = station.placement.sizeXTiles == 1 ? m_stationDamageSmallAsset : m_stationDamageAsset;
    const Neuron::SpriteSheet& damageSheet = damage.Sheet();
    const Neuron::PixelPoint damageAnchorPixels = SlicePoint(damageSheet, std::string(STATION_DAMAGE_ANCHOR));
    for (std::size_t breach = 0; breach < STATION_BREACH_COUNT; ++breach)
    {
      const Neuron::SpriteSlice* point = sheet.FindSlice("Breach_" + std::to_string(breach + 1));
      if (overlays[breach] == BreachOverlay::None || point == nullptr)
      {
        continue;
      }
      const Neuron::SpriteTag& tag = *damageSheet.FindTag(overlays[breach] == BreachOverlay::Heavy ? HEAVY_DAMAGE_TAG : LIGHT_DAMAGE_TAG);
      const Neuron::AnimationPosition burn =
        Neuron::FrameAt(damageSheet, tag, m_renderClockMs + breach * BREACH_PHASE_MS, Neuron::PlayMode::Loop);
      const Neuron::PixelPoint atPixels = originPixels + Neuron::PixelPoint{point->boundsPixels.x, point->boundsPixels.y};
      Neuron::SpriteInstance instance;
      if (damage.FrameInstance(burn.frameIndex, atPixels - damageAnchorPixels, instance))
      {
        drawn.overlays[breach] = instance;
      }
    }

    // A stage's explosion at its newest breach, or the destruction's over the footprint's middle.
    const Neuron::SpriteSlice* blastPoint =
      station.blastLarge ? nullptr : sheet.FindSlice("Breach_" + std::to_string(station.blastBreach + 1));
    const Neuron::PixelPoint middlePixels =
      station.topCornerPixels + Neuron::PixelPoint{8 * (station.placement.sizeXTiles - station.placement.sizeYTiles),
                                                   4 * (station.placement.sizeXTiles + station.placement.sizeYTiles)};
    const Neuron::PixelPoint blastPixels =
      originPixels + (blastPoint != nullptr ? Neuron::PixelPoint{blastPoint->boundsPixels.x, blastPoint->boundsPixels.y} : middlePixels);
    overlayOnce(station.blastLarge ? m_stationWreckBlastAsset : m_stationBlastAsset, EXPLODE_TAG, blastPixels, station.blastStartMs,
                drawn.overlays[STATION_BREACH_COUNT]);
  }

  // The rocks, on the own ship's tick, as it is drawn between its last two: a ship resting against one stays against it on
  // screen, and the camera, which follows the ship, does not make them shake (ADR-023). Never ramp-swapped.
  const double rockTick = static_cast<double>(m_predictedTick) - 1.0 + static_cast<double>(fraction);
  const std::vector<DrawnRock> drawnRocks = m_rocks.RocksAt(rockTick);
  for (const DrawnRock& rock : drawnRocks)
  {
    const auto sizeIndex = static_cast<std::size_t>(rock.size);
    const Neuron::SpriteAsset& asset = m_rockAssets[sizeIndex];
    const Neuron::SpriteSheet& sheet = asset.Sheet();
    const Neuron::PixelPoint originPixels =
      Neuron::RoundToPixel(Neuron::Project(rock.positionWorld)) - cameraPixels - m_rockAnchorsPixels[sizeIndex];
    const Neuron::AnimationPosition position = Neuron::FrameAt(sheet, sheet.WholeSheet(), m_renderClockMs, Neuron::PlayMode::Loop);
    add(asset, position.frameIndex, originPixels, rock.footprintWorld, ROCK_DRAW_IDS | (rock.id & ROCK_DRAW_ID_MASK),
        {PickKind::Rock, rock.id}, &m_rockPickMasks[sizeIndex]);
  }

  const auto addShot =
    [this, &add, &laserSheet, laserCenterPixels, cameraPixels](const ShotFired& _shot, float _ticksInFlight, std::uint32_t _drawId)
  {
    const Neuron::WorldVector shotWorld = ShotPositionWorld(_shot, _ticksInFlight);
    const Neuron::PixelPoint originPixels = Neuron::RoundToPixel(Neuron::Project(shotWorld)) - cameraPixels - laserCenterPixels;
    const Neuron::AnimationPosition position = Neuron::FrameAt(
      laserSheet, *m_shotFlyTags[static_cast<std::size_t>(Neuron::DirectionIndex(_shot.heading))], m_renderClockMs, Neuron::PlayMode::Loop);
    add(m_laserAsset, position.frameIndex, originPixels, EffectBoundsWorld(shotWorld), _drawId);
  };

  // The server's shots, on the delayed clock.
  for (const ShotFired& shot : m_shots)
  {
    addShot(shot, static_cast<float>(drawTick - static_cast<double>(shot.tick)), SHOT_DRAW_IDS | (shot.shotId & SHOT_DRAW_ID_MASK));
  }

  // The own ship's, in the present with the ship: a shot fired this tick is still at the gun. Each stops on its station
  // with a hit, and is gone for the eye into any enemy drawn in its way; whether it struck that ship is the server's to say.
  const float clientTick = static_cast<float>(m_clientTick) - 1.0f + fraction;
  for (PredictedShot& predicted : m_predictedShots)
  {
    if (predicted.finished)
    {
      continue;
    }
    const float ticksInFlight = clientTick - static_cast<float>(predicted.shot.tick);
    if (ticksInFlight >= predicted.endTicksInFlight)
    {
      predicted.finished = true;
      if (predicted.endsOnStation && !predicted.hidden)
      {
        StartEffect(m_laserAsset, HIT_TAG, predicted.hitWorld);
      }
      continue;
    }
    const Neuron::WorldVector shotWorld = ShotPositionWorld(predicted.shot, ticksInFlight);
    // It is gone where its last tick of flight enters the hull box of an enemy as drawn: the box the server strikes (ADR-033).
    const Neuron::WorldVector lastWorld = ShotPositionWorld(predicted.shot, std::max(ticksInFlight - 1.0f, 0.0f));
    predicted.hidden =
      predicted.hidden || std::ranges::any_of(m_others,
                                              [lastWorld, shotWorld](const OtherShip& _other)
                                              {
                                                return _other.ship.faction != PLAYER_FACTION &&
                                                       FirstHullEntry(lastWorld, shotWorld, {_other.ship.positionWorld, _other.ship.facing},
                                                                      ShipHullBox(_other.ship.shipClass))
                                                         .has_value();
                                              });
    if (!predicted.hidden)
    {
      addShot(predicted.shot, ticksInFlight, PREDICTED_SHOT_DRAW_IDS | (predicted.shot.shooterSequence & SHOT_DRAW_ID_MASK));
    }
  }
  // A finished shot the server has already matched has nothing left to wait for.
  std::erase_if(m_predictedShots, [](const PredictedShot& _predicted) { return _predicted.finished && _predicted.shot.shotId != 0; });

  // Effects at a point play once and are gone, each drifting with what made it. An explosion hands on to its debris
  // where it finished.
  std::vector<PointEffect> followers;
  std::erase_if(m_effects,
                [this, &followers](const PointEffect& _effect)
                {
                  const std::uint64_t elapsedMs = m_renderClockMs - _effect.startMs;
                  if (!Neuron::FrameAt(_effect.asset->Sheet(), *_effect.tag, elapsedMs, Neuron::PlayMode::Hold).finished)
                  {
                    return false;
                  }
                  if (_effect.followTag != nullptr)
                  {
                    followers.push_back({&m_debrisAsset, _effect.followTag,
                                         DriftPositionWorld(_effect.originWorld, _effect.velocityTilesPerSecond, elapsedMs),
                                         _effect.velocityTilesPerSecond, m_renderClockMs, _effect.drawId, nullptr, 0,
                                         _effect.followRampIndex});
                  }
                  return true;
                });
  m_effects.insert(m_effects.end(), followers.begin(), followers.end());
  for (const PointEffect& effect : m_effects)
  {
    const std::uint64_t elapsedMs = m_renderClockMs - effect.startMs;
    const Neuron::WorldVector effectWorld = DriftPositionWorld(effect.originWorld, effect.velocityTilesPerSecond, elapsedMs);
    const Neuron::SpriteSheet& sheet = effect.asset->Sheet();
    const Neuron::PixelPoint originPixels = Neuron::RoundToPixel(Neuron::Project(effectWorld)) - cameraPixels - CanvasCenter(sheet);
    const Neuron::AnimationPosition position = Neuron::FrameAt(sheet, *effect.tag, elapsedMs, Neuron::PlayMode::Hold);
    Drawable& drawable = add(*effect.asset, position.frameIndex, originPixels, EffectBoundsWorld(effectWorld), effect.drawId);
    if (drawable.sprite.has_value())
    {
      drawable.sprite->rampIndex = effect.rampIndex; // the debris of a ship; every other effect is as drawn
    }
  }

  Neuron::DrawOrder order = Neuron::ComputeDrawOrder(items);
  for (const std::size_t index : order.backToFront)
  {
    const Drawable& drawable = drawables[index];
    if (drawable.sprite.has_value())
    {
      _renderer.Draw(*drawable.sprite);
    }
    for (const std::optional<Neuron::SpriteInstance>& overlay : drawable.overlays)
    {
      if (overlay.has_value())
      {
        _renderer.Draw(*overlay);
      }
    }
  }
  // What the next frame's clicks pick from: this frame, as the player sees it.
  m_drawOrder = std::move(order.backToFront);
  m_drawnLayout = _renderer.Layout();
  m_drawnCameraPixels = cameraPixels;

  // Over the world and under the HUD, in the world's pixels so they scale with the zoom as the ships do: a bracket round each
  // selected Miner's drawn pixels, and the last order's marker while it shows (ADR-029).
  const auto drawSelectionArt = [this, &_renderer](Neuron::PixelRect _texels, Neuron::PixelPoint _viewPixels)
  {
    Neuron::SpriteInstance instance;
    instance.xPixels = _viewPixels.x;
    instance.yPixels = _viewPixels.y;
    instance.widthPixels = static_cast<std::uint32_t>(_texels.width);
    instance.heightPixels = static_cast<std::uint32_t>(_texels.height);
    instance.texelX = static_cast<std::uint32_t>(_texels.x);
    instance.texelY = static_cast<std::uint32_t>(_texels.y);
    instance.textureSlot = m_selectionAsset.TextureSlot();
    _renderer.Draw(instance);
  };
  for (const DrawnSprite& drawn : m_drawn)
  {
    if (drawn.target.kind != PickKind::OwnMiner || drawn.mask == nullptr || !m_selection.IsSelected(drawn.target.id))
    {
      continue;
    }
    if (const std::optional<Neuron::PixelRect> bounds = drawn.mask->OpaqueBounds(drawn.frameIndex); bounds.has_value())
    {
      const Neuron::PixelRect boundsPixels{bounds->x + drawn.canvasOriginPixels.x, bounds->y + drawn.canvasOriginPixels.y, bounds->width,
                                           bounds->height};
      for (const BracketPiece& piece : BracketPieces(m_selectionArt, boundsPixels))
      {
        drawSelectionArt(piece.texels, piece.viewPixels);
      }
    }
  }
  if (m_orderMarker.has_value() && m_renderClockMs - m_orderMarker->startMs >= ORDER_MARKER_MS)
  {
    m_orderMarker.reset();
  }
  if (m_orderMarker.has_value())
  {
    // On a rock, where the rock is now; on the Starbase, where it was clicked.
    Neuron::WorldVector markerWorld = m_orderMarker->clickedWorld;
    if (m_orderMarker->target.kind == PickKind::Rock)
    {
      const auto rock = std::ranges::find(drawnRocks, m_orderMarker->target.id, &DrawnRock::id);
      if (rock != drawnRocks.end())
      {
        markerWorld = rock->positionWorld;
      }
    }
    const Neuron::PixelPoint centerPixels = Neuron::RoundToPixel(Neuron::Project(markerWorld)) - cameraPixels;
    drawSelectionArt(m_selectionArt.markerTexels, MarkerOriginPixels(m_selectionArt, centerPixels));
  }

#if defined(_DEBUG)
  // F9's shot diagnostics, in the window's pixels: over the world, where the server has its hitboxes now, and under the HUD.
  Neuron::OverlayBatch diagnostics(_renderer.Layout().standardScale);
  m_shotDiagnostics.Build(_renderer.Layout(), cameraPixels, m_renderClockMs, diagnostics);
  _renderer.DrawOverlays(diagnostics.Instances());
#endif

  // The HUD over everything, at the standard level's whole-number scale whatever the zoom (Design/HUD.md, ADR-021).
  std::vector<SensedShip> otherShips;
  otherShips.reserve(m_others.size());
  std::ranges::transform(m_others, std::back_inserter(otherShips), &OtherShip::ship);
  const Neuron::SpriteAsset& ownAsset = AssetFor(m_ownShipClass);
  HudFrame hud;
  hud.sessionTicks = m_clientTick;
  hud.delayMs = m_delayMs;
  hud.jitterMs = m_jitterMs;
  hud.ownShipPresent = m_ownShipPresent;
  hud.inSafeZone = m_ownShipPresent && m_prediction.InSafeZone();
  hud.ownShipClass = m_ownShipClass;
  hud.ownFaction = m_ownFaction;
  hud.ownRampIndex = RampIndexFor(m_ownFaction);
  hud.hullPercent = m_ownHullPercent;
  hud.shieldPercent = m_ownShieldPercent;
  hud.ownShipWorld = shipWorld;
  hud.otherShips = otherShips;
  hud.viewPixels = {cameraPixels.x, cameraPixels.y, viewPixels.widthPixels, viewPixels.heightPixels};
  hud.ownShipSheet = &ownAsset.Sheet();
  hud.ownShipTextureSlot = ownAsset.TextureSlot();
  hud.stockpileOre = m_stockpileOre;
  hud.minerRows = m_minerRows;
  hud.selectedShipIds = m_selection.Selected();
  const std::vector<DrawnRock> hudRocks = m_rocks.RocksAt(rockTick);
  hud.rocks = hudRocks;
  m_story.NoteMinerSelection(!m_selection.Selected().empty(), m_clientTick);
  const StoryPanels story = m_story.Panels(m_clientTick);
  hud.story = &story;
  Neuron::OverlayBatch overlay(_renderer.Layout().standardScale);
  m_hud.Build(hud, _renderer.Layout().windowPixels, overlay);
  _renderer.DrawOverlays(overlay.Instances());
}

std::vector<OrderRequest> FlightScene::Click(Neuron::MouseButton _button, Neuron::PixelPoint _cursorWindowPixels, bool _shift)
{
  if (HudClaimsClick(_cursorWindowPixels, _button, _shift))
  {
    return {};
  }
  ClickOutcome outcome = RouteClick(m_selection, _button, _shift, m_drawn, m_drawOrder, _cursorWindowPixels, m_drawnLayout);
  if (!outcome.orders.empty() && outcome.picked.has_value())
  {
    const Neuron::PixelVector cursorCenterPixels{static_cast<float>(_cursorWindowPixels.x) + 0.5f,
                                                 static_cast<float>(_cursorWindowPixels.y) + 0.5f};
    m_orderMarker =
      OrderMarker{*outcome.picked, Neuron::WindowToWorld(m_drawnLayout, m_drawnCameraPixels, cursorCenterPixels), m_renderClockMs};
  }
  return std::move(outcome.orders);
}

bool FlightScene::HudClaimsClick(Neuron::PixelPoint _cursorWindowPixels, Neuron::MouseButton _button, bool _shift)
{
  if (!m_hud.HitTest(_cursorWindowPixels))
  {
    return false;
  }
  // A left-click on a Miner's row selects it as a click on its sprite would, and one on the skip offer's buttons answers it;
  // anything else on a panel is swallowed.
  if (_button == Neuron::MouseButton::Left)
  {
    if (const std::optional<EntityId> shipId = m_hud.MinerShipAt(_cursorWindowPixels))
    {
      m_selection.Click(*shipId, _shift);
    }
    else if (const std::optional<StoryChoice> choice = m_hud.StoryChoiceAt(_cursorWindowPixels))
    {
      if (const std::optional<StoryChoice> chosen = m_story.Choose(*choice, m_clientTick))
      {
        m_storyRequest = StoryRequest{*chosen};
      }
    }
  }
  return true;
}

const Neuron::SpriteAsset& FlightScene::AssetFor(ShipClass _shipClass) const noexcept
{
  switch (_shipClass)
  {
  case ShipClass::Destroyer:
    return m_destroyerAsset;
  case ShipClass::Miner:
    return m_minerAsset;
  case ShipClass::Frigate:
    break;
  }
  return m_shipAsset;
}

void FlightScene::ReleaseEvents(double _drawTick)
{
  const TimelineEvents events = m_timeline.Release(_drawTick);
  for (const ShotFired& fired : events.shotsFired)
  {
    if (IsOwnShot(fired.shotId))
    {
      continue; // drawn already, in the present
    }
    m_shots.push_back(fired);
    const auto shooter = std::ranges::find(m_others, fired.shooterId, [](const OtherShip& _other) { return _other.ship.id; });
    if (shooter != m_others.end())
    {
      shooter->muzzleStartMs = m_renderClockMs;
    }
  }
  for (const ShotEnded& ended : events.shotsEnded)
  {
    // A predicted shot played its own station hit; a ship it struck plays here, where the ship is drawn.
    const bool own = IsOwnShot(ended.shotId);
    std::erase_if(m_shots, [&ended](const ShotFired& _shot) { return _shot.shotId == ended.shotId; });
    std::erase_if(m_ownShots, [&ended](const OwnShot& _shot) { return _shot.shotId == ended.shotId; });
    switch (ended.reason)
    {
    case ShotEndReason::Expired:
      break;
    case ShotEndReason::Station:
    case ShotEndReason::Rock:
      if (!own)
      {
        StartEffect(m_laserAsset, HIT_TAG, ended.positionWorld);
      }
      break;
    case ShotEndReason::Shield:
      StartHit(HitKind::Shield, ended.targetId, ended.positionWorld);
      break;
    case ShotEndReason::Hull:
      StartHit(HitKind::Hull, ended.targetId, ended.positionWorld);
      break;
    }
  }
  // A ram shows on each ship what it did to it; two hulls struck show one hit where they met.
  for (const ShipsCollided& collided : events.collisions)
  {
    StartHit(collided.firstHit, collided.firstId, collided.positionWorld);
    StartHit(collided.firstHit == HitKind::Hull && collided.secondHit == HitKind::Hull ? HitKind::None : collided.secondHit,
             collided.secondId, collided.positionWorld);
  }
  // The own ship's destruction and return played when the snapshot came, with the ship in the present.
  for (const ShipDestroyed& destroyed : events.destroyed)
  {
    if (!WasOwnShip(destroyed.shipId))
    {
      StartDestruction(destroyed, ClassOf(destroyed.shipId), RampIndexOf(destroyed.shipId));
      m_destroyedIds.push_back(destroyed.shipId);
    }
  }
  for (const ShipArrived& arrived : events.arrived)
  {
    if (!WasOwnShip(arrived.shipId))
    {
      StartEffect(EffectsFor(ClassOf(arrived.shipId)).arrival, JUMP_IN_TAG, arrived.positionWorld);
    }
  }
  // A shot whose end the sensors missed would otherwise fly on forever.
  const auto outlived = [_drawTick](std::uint32_t _tick) { return _drawTick - static_cast<double>(_tick) > LASER_LIFETIME_TICKS + 1; };
  std::erase_if(m_shots, [&outlived](const ShotFired& _shot) { return outlived(_shot.tick); });
  std::erase_if(m_ownShots, [&outlived](const OwnShot& _shot) { return outlived(_shot.tick); });
}

void FlightScene::SyncOtherShips(double _drawTick)
{
  std::vector<SensedShip> ships = m_timeline.ShipsAt(_drawTick);
  // A ship whose destruction the delayed clock has reached is gone, though a snapshot from before it may still hold it.
  std::erase_if(m_destroyedIds, [&ships](EntityId _id) { return std::ranges::find(ships, _id, &SensedShip::id) == ships.end(); });
  std::erase_if(ships, [this](const SensedShip& _ship) { return std::ranges::find(m_destroyedIds, _ship.id) != m_destroyedIds.end(); });
  std::erase_if(m_others,
                [&ships](const OtherShip& _other) { return std::ranges::find(ships, _other.ship.id, &SensedShip::id) == ships.end(); });
  for (const SensedShip& sensed : ships)
  {
    const auto known = std::ranges::find(m_others, sensed.id, [](const OtherShip& _other) { return _other.ship.id; });
    if (known != m_others.end())
    {
      known->ship = sensed;
      continue;
    }
    OtherShip other;
    other.ship = sensed;
    std::string error;
    // Cannot fail: Load checked every ship sheet has every tag.
    if (ShipEngineAnimation::Create(AssetFor(sensed.shipClass).Sheet(), sensed.facing, other.animation, error))
    {
      m_others.push_back(std::move(other));
    }
  }
}

bool FlightScene::IsOwnShot(std::uint32_t _shotId) const noexcept
{
  return std::ranges::find(m_ownShots, _shotId, &OwnShot::shotId) != m_ownShots.end();
}

const FlightScene::SizedEffects& FlightScene::EffectsFor(ShipClass _shipClass) const noexcept
{
  return m_sizedEffects[static_cast<std::size_t>(_shipClass)];
}

ShipClass FlightScene::ClassOf(EntityId _shipId) const noexcept
{
  if (WasOwnShip(_shipId))
  {
    return m_ownShipClass;
  }
  return m_timeline.ShipClassOf(_shipId).value_or(ShipClass::Frigate);
}

std::uint8_t FlightScene::RampIndexOf(EntityId _shipId) const noexcept
{
  if (WasOwnShip(_shipId))
  {
    return RampIndexFor(m_ownFaction);
  }
  const std::optional<Faction> faction = m_timeline.FactionOf(_shipId);
  return faction.has_value() ? RampIndexFor(*faction) : std::uint8_t{0};
}

bool FlightScene::WasOwnShip(EntityId _shipId) const noexcept
{
  return std::ranges::find(m_ownShipIds, _shipId) != m_ownShipIds.end();
}

void FlightScene::SetStationState(std::size_t _index, StationState _state)
{
  if (_index >= m_stations.size() || m_stations[_index].state == _state)
  {
    return;
  }
  Station& station = m_stations[_index];
  const StationState was = station.state;
  station.state = _state;
  station.changedMs = m_renderClockMs;
  station.powerUpStartMs.reset();
  if (_state.stage == StationStage::Destroyed && was.stage != StationStage::Destroyed)
  {
    station.blastStartMs = m_renderClockMs;
    station.blastLarge = true;
  }
  else if (_state.stage > was.stage && _state.stage != StationStage::Destroyed)
  {
    station.blastStartMs = m_renderClockMs;
    station.blastLarge = false;
    station.blastBreach = NewestBreach(_state.stage);
  }
  else if (_state.stage == StationStage::Intact && was.stage == StationStage::Intact && _state.powered && !was.powered &&
           station.asset.Sheet().FindTag(POWER_UP_TAG) != nullptr)
  {
    station.powerUpStartMs = m_renderClockMs;
  }
}

#if defined(_DEBUG)
void FlightScene::StepStationStatesForReview()
{
  using enum StationStage;
  constexpr std::array<StationState, 9> STEPS = {{{Intact, true},
                                                  {Intact, false},
                                                  {Intact, true},
                                                  {Damaged1, true},
                                                  {Damaged2, true},
                                                  {Damaged3, true},
                                                  {Damaged4, true},
                                                  {Damaged5, true},
                                                  {Destroyed, true}}};
  m_reviewStep = (m_reviewStep + 1) % STEPS.size();
  for (std::size_t index = 0; index < m_stations.size(); ++index)
  {
    SetStationState(index, STEPS[m_reviewStep]);
  }
}
#endif

void FlightScene::StartEffect(const Neuron::SpriteAsset& _asset, std::string_view _tag, Neuron::WorldVector _positionWorld,
                              Neuron::WorldVector _velocityTilesPerSecond, const Neuron::SpriteTag* _followTag,
                              std::uint8_t _followRampIndex)
{
  m_effects.push_back({&_asset, _asset.Sheet().FindTag(_tag), _positionWorld, _velocityTilesPerSecond, m_renderClockMs,
                       EFFECT_DRAW_IDS | (m_nextEffectDrawId++ & DRAW_ID_MASK), _followTag, _followRampIndex});
}

void FlightScene::StartDestruction(const ShipDestroyed& _destroyed, ShipClass _shipClass, std::uint8_t _rampIndex)
{
  StartEffect(EffectsFor(_shipClass).explosion, EXPLODE_TAG, _destroyed.positionWorld, _destroyed.velocityTilesPerSecond,
              m_debrisAsset.Sheet().FindTag(DebrisTagFor(_destroyed.shipId)), _rampIndex);
}

void FlightScene::StartShieldHit(EntityId _shipId)
{
  if (_shipId != 0 && _shipId == m_ownShipId)
  {
    m_shieldStartMs = m_renderClockMs;
    return;
  }
  const auto other = std::ranges::find(m_others, _shipId, [](const OtherShip& _other) { return _other.ship.id; });
  if (other != m_others.end())
  {
    other->shieldStartMs = m_renderClockMs;
  }
}

void FlightScene::StartHit(HitKind _kind, EntityId _shipId, Neuron::WorldVector _positionWorld)
{
  if (_kind == HitKind::Shield)
  {
    StartShieldHit(_shipId);
  }
  else if (_kind == HitKind::Hull)
  {
    StartEffect(m_laserAsset, HIT_TAG, _positionWorld);
  }
}

} // namespace Game
