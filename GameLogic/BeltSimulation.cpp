#include "pch.h"

#include "BeltSimulation.h"

#include "MiningTuning.h"

#include <algorithm>
#include <cmath>

namespace Game
{

namespace
{

constexpr std::uint8_t ROCK_SIZE_COUNT = 3;
constexpr std::size_t BELT_HEADER_BYTES = 4 + 4 + 4 + 4 + 4; // the generator (two words), next id, next refill, rock count
constexpr std::size_t BELT_ROCK_BYTES = 21;                  // id, size, ore, entry tick, entry position

/// True when a rock of _radiusTiles at _centerWorld overlaps none of _rocks where they are on _tick.
[[nodiscard]] bool IsClear(Neuron::WorldVector _centerWorld, float _radiusTiles, const std::vector<Rock>& _rocks,
                           std::uint32_t _tick) noexcept
{
  return std::ranges::none_of(_rocks,
                              [&](const Rock& _rock)
                              {
                                return Neuron::Length(RockPositionWorld(_rock, static_cast<double>(_tick)) - _centerWorld) <
                                       RockRadiusTiles(_rock.size) + _radiusTiles;
                              });
}

} // namespace

BeltSimulation::BeltSimulation(std::uint64_t _seed, std::uint32_t _tick)
{
  m_state.randomState = _seed;
  m_state.nextRefillTick = _tick + static_cast<std::uint32_t>(BELT_REFILL_TICKS);
  // One rock in each equal stretch of the length, somewhere along it, so the start rocks are spread end to end.
  const float stretchTiles = MVP_BELT.lengthTiles / static_cast<float>(BELT_START_ROCKS);
  for (int index = 0; index < BELT_START_ROCKS; ++index)
  {
    Enter(_tick, stretchTiles * static_cast<float>(index), stretchTiles);
  }
}

void BeltSimulation::Step(std::uint32_t _tick)
{
  while (m_state.nextRefillTick <= _tick)
  {
    if (m_state.rocks.size() < static_cast<std::size_t>(BELT_MAX_ROCKS))
    {
      Enter(m_state.nextRefillTick, 0.0f, 0.0f);
    }
    m_state.nextRefillTick += static_cast<std::uint32_t>(BELT_REFILL_TICKS);
  }
  std::erase_if(m_state.rocks,
                [this, _tick](const Rock& _rock)
                {
                  if (!HasLeftBelt(_rock, _tick))
                  {
                    return false;
                  }
                  m_events.gone.push_back({_rock.id});
                  return true;
                });
}

int BeltSimulation::Mine(RockId _rockId, int _oreWanted)
{
  const auto rock = std::ranges::find(m_state.rocks, _rockId, &Rock::id);
  if (rock == m_state.rocks.end() || _oreWanted <= 0)
  {
    return 0;
  }
  const int takenOre = std::min(_oreWanted, rock->oreLeft);
  rock->oreLeft -= takenOre;
  if (rock->oreLeft == 0)
  {
    m_events.gone.push_back({rock->id});
    m_state.rocks.erase(rock);
    return takenOre;
  }
  const RockSize size = RockSizeForOre(rock->oreLeft);
  if (size != rock->size)
  {
    rock->size = size;
    m_events.changed.push_back({rock->id, size, rock->oreLeft});
  }
  return takenOre;
}

const Rock* BeltSimulation::FindRock(RockId _rockId) const noexcept
{
  const auto rock = std::ranges::find(m_state.rocks, _rockId, &Rock::id);
  return rock != m_state.rocks.end() ? &*rock : nullptr;
}

BeltEvents BeltSimulation::TakeEvents()
{
  return std::exchange(m_events, {});
}

void BeltSimulation::Restore(const BeltState& _state)
{
  m_state = _state;
  m_events = {};
}

std::uint64_t BeltSimulation::NextRandom() noexcept
{
  // SplitMix64: a fixed, portable sequence for a given seed.
  m_state.randomState += 0x9E3779B97F4A7C15ULL;
  std::uint64_t z = m_state.randomState;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}

float BeltSimulation::NextUnit() noexcept
{
  // The top 24 bits fit a float exactly, so the result is below 1 and the same everywhere.
  return static_cast<float>(NextRandom() >> 40) / 16777216.0f;
}

void BeltSimulation::Enter(std::uint32_t _tick, float _alongTiles, float _alongSpanTiles)
{
  Rock rock;
  rock.id = m_state.nextRockId++;
  rock.size = static_cast<RockSize>(NextRandom() % ROCK_SIZE_COUNT);
  rock.oreLeft = RockFullOre(rock.size);
  rock.entryTick = _tick;
  // The whole rock lies inside the band's width.
  const float radiusTiles = RockRadiusTiles(rock.size);
  const float acrossSpanTiles = MVP_BELT.widthTiles - 2.0f * radiusTiles;
  for (int attempt = 0; attempt < BELT_PLACEMENT_TRIES; ++attempt)
  {
    const float alongTiles = _alongTiles + NextUnit() * _alongSpanTiles;
    const float acrossTiles = (NextUnit() - 0.5f) * acrossSpanTiles;
    rock.entryWorld = BeltPointWorld(MVP_BELT, alongTiles, acrossTiles);
    if (IsClear(rock.entryWorld, radiusTiles, m_state.rocks, _tick))
    {
      break;
    }
  }
  m_state.rocks.push_back(rock);
  m_events.entered.push_back({rock});
}

void EncodeBelt(Neuron::ByteWriter& _writer, const BeltState& _state)
{
  _writer.Reserve(_writer.Bytes().size() + BELT_HEADER_BYTES + _state.rocks.size() * BELT_ROCK_BYTES);
  _writer.WriteUint32(static_cast<std::uint32_t>(_state.randomState >> 32));
  _writer.WriteUint32(static_cast<std::uint32_t>(_state.randomState & 0xFFFFFFFFu));
  _writer.WriteUint32(_state.nextRockId);
  _writer.WriteUint32(_state.nextRefillTick);
  _writer.WriteUint32(static_cast<std::uint32_t>(_state.rocks.size()));
  for (const Rock& rock : _state.rocks)
  {
    _writer.WriteUint32(rock.id);
    _writer.WriteUint8(static_cast<std::uint8_t>(rock.size));
    _writer.WriteUint32(static_cast<std::uint32_t>(rock.oreLeft));
    _writer.WriteUint32(rock.entryTick);
    _writer.WriteFloat(rock.entryWorld.x);
    _writer.WriteFloat(rock.entryWorld.y);
  }
}

bool DecodeBelt(Neuron::ByteReader& _reader, BeltState& _outState)
{
  BeltState state;
  std::uint32_t randomHigh = 0;
  std::uint32_t randomLow = 0;
  std::uint32_t count = 0;
  if (!_reader.ReadUint32(randomHigh) || !_reader.ReadUint32(randomLow) || !_reader.ReadUint32(state.nextRockId) ||
      !_reader.ReadUint32(state.nextRefillTick) || !_reader.ReadUint32(count) || count > _reader.RemainingBytes() / BELT_ROCK_BYTES)
  {
    return false;
  }
  state.randomState = (static_cast<std::uint64_t>(randomHigh) << 32) | randomLow;
  state.rocks.resize(count);
  RockId previousId = 0;
  for (Rock& rock : state.rocks)
  {
    std::uint8_t size = 0;
    std::uint32_t ore = 0;
    if (!_reader.ReadUint32(rock.id) || !_reader.ReadUint8(size) || !_reader.ReadUint32(ore) || !_reader.ReadUint32(rock.entryTick) ||
        !_reader.ReadFloat(rock.entryWorld.x) || !_reader.ReadFloat(rock.entryWorld.y))
    {
      return false;
    }
    if (size >= ROCK_SIZE_COUNT || ore == 0 || ore > static_cast<std::uint32_t>(ROCK_ORE_LARGE) ||
        RockSizeForOre(static_cast<int>(ore)) != static_cast<RockSize>(size) || rock.id <= previousId || rock.id >= state.nextRockId ||
        !std::isfinite(rock.entryWorld.x) || !std::isfinite(rock.entryWorld.y))
    {
      return false;
    }
    rock.size = static_cast<RockSize>(size);
    rock.oreLeft = static_cast<int>(ore);
    previousId = rock.id;
  }
  _outState = std::move(state);
  return true;
}

} // namespace Game
